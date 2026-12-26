#define _GNU_SOURCE
#include "prices.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/* UTF-8 en-dash (U+2013), used by the current-period label. */
#define ENDASH "\xe2\x80\x93"

uint32_t price_color_rgb(double price)
{
    if (price < 3.0)
        return 0x087f19;
    if (price < 6.0)
        return 0x35cf32;
    if (price < 10.0)
        return 0xf4df00;
    if (price < 15.0)
        return 0xfa7b00;
    if (price <= 30.0)
        return 0xed1d42;
    return 0x762db5;
}

bool prices_parse_rfc3339(const char *s, int64_t *out_epoch)
{
    if (!s || !out_epoch)
        return false;

    int y, mo, d, h, mi, sec;
    /* Accept "YYYY-MM-DDTHH:MM:SS" with an optional ".fff" fraction. */
    if (sscanf(s, "%d-%d-%dT%d:%d:%d", &y, &mo, &d, &h, &mi, &sec) != 6)
        return false;

    struct tm tm_utc;
    memset(&tm_utc, 0, sizeof(tm_utc));
    tm_utc.tm_year = y - 1900;
    tm_utc.tm_mon = mo - 1;
    tm_utc.tm_mday = d;
    tm_utc.tm_hour = h;
    tm_utc.tm_min = mi;
    tm_utc.tm_sec = sec;
    int64_t epoch = (int64_t)timegm(&tm_utc);

    /* Timezone designator: 'Z' (UTC) or ±HH:MM offset after the seconds field.
     * The date uses '-' too, so only look for the offset past index 11. */
    const char *tz = strchr(s, 'Z');
    if (!tz)
        tz = strchr(s, 'z');
    if (tz) {
        *out_epoch = epoch; /* Z == UTC */
        return true;
    }

    const char *off = NULL;
    for (const char *q = s + 11; *q; q++) {
        if (*q == '+' || *q == '-') {
            off = q;
            break;
        }
    }
    if (!off) {
        *out_epoch = epoch; /* no designator: assume UTC */
        return true;
    }

    int sign = (*off == '+') ? 1 : -1;
    int oh = 0, om = 0;
    if (sscanf(off + 1, "%d:%d", &oh, &om) == 2) {
        *out_epoch = epoch - (int64_t)(oh * 3600 + om * 60) * sign;
        return true;
    }
    *out_epoch = epoch;
    return true;
}

/* Local-time helpers ------------------------------------------------------*/

static void epoch_to_local_tm(int64_t epoch, struct tm *out)
{
    time_t t = (time_t)epoch;
    localtime_r(&t, out);
}

/* UTC epoch of the start of the local hour containing `now` (DST-aware via
 * mktime, mirroring chrono's Local.from_local_datetime + to Utc). */
static int64_t local_hour_window_start(int64_t now)
{
    struct tm tm;
    epoch_to_local_tm(now, &tm);
    tm.tm_min = 0;
    tm.tm_sec = 0;
    return (int64_t)mktime(&tm);
}

/* UTC epoch of the next local midnight after `now`. */
static int64_t next_local_midnight(int64_t now)
{
    struct tm tm;
    epoch_to_local_tm(now, &tm);
    tm.tm_mday += 1;
    tm.tm_hour = 0;
    tm.tm_min = 0;
    tm.tm_sec = 0;
    return (int64_t)mktime(&tm); /* mktime normalises month/year rollover */
}

/* UTC epoch of the next 15:00 EET (fixed UTC+2, no DST). */
static int64_t next_15_eet(int64_t now)
{
    int64_t eet_now = now + 2 * 3600;
    time_t eet_tt = (time_t)eet_now; /* gmtime_r wants time_t*, not int64_t* (32-bit ARM) */
    struct tm eet;
    gmtime_r(&eet_tt, &eet);
    struct tm target;
    memset(&target, 0, sizeof(target));
    target.tm_year = eet.tm_year;
    target.tm_mon = eet.tm_mon;
    target.tm_mday = eet.tm_mday;
    target.tm_hour = 13; /* 15:00 EET == 13:00 UTC */
    int64_t cand = (int64_t)timegm(&target);
    if (cand <= now)
        cand += 86400;
    return cand;
}

int64_t prices_next_price_refresh_at(int64_t now)
{
    int64_t a = next_local_midnight(now);
    int64_t b = next_15_eet(now);
    return a < b ? a : b;
}

int64_t prices_next_chart_window_at(int64_t now)
{
    return local_hour_window_start(now) + 3600;
}

/* Sampling + aggregation --------------------------------------------------*/

static int slot_cmp(const void *a, const void *b)
{
    const price_slot_t *sa = (const price_slot_t *)a;
    const price_slot_t *sb = (const price_slot_t *)b;
    if (sa->starts_at < sb->starts_at)
        return -1;
    if (sa->starts_at > sb->starts_at)
        return 1;
    return 0;
}

bool prices_build_chart_data(const price_slot_t *slots, int slot_count, int64_t now,
                             chart_data_t *out)
{
    if (!slots || slot_count <= 0 || !out)
        return false;

    price_slot_t *sorted = malloc(sizeof(price_slot_t) * (size_t)slot_count);
    if (!sorted)
        return false;
    memcpy(sorted, slots, sizeof(price_slot_t) * (size_t)slot_count);
    qsort(sorted, (size_t)slot_count, sizeof(price_slot_t), slot_cmp);

    /* Current interval must be covered by the feed. */
    const price_slot_t *current = NULL;
    for (int i = 0; i < slot_count; i++) {
        if (sorted[i].starts_at <= now && now < sorted[i].ends_at) {
            current = &sorted[i];
            break;
        }
    }
    if (!current) {
        free(sorted);
        return false;
    }

    int64_t ring_window_start = current->starts_at;
    int64_t chart_window_start = local_hour_window_start(now);

    double ring_q[PRICE_RING_SLOTS];
    double chart_q[PRICE_RING_SLOTS];
    /* inline sampling (scan all slots per midpoint) */
    for (int i = 0; i < PRICE_RING_SLOTS; i++) {
        int64_t st = ring_window_start + (int64_t)i * 15 * 60 + 450;
        ring_q[i] = NAN;
        for (int j = 0; j < slot_count; j++) {
            if (sorted[j].starts_at <= st && st < sorted[j].ends_at) {
                ring_q[i] = sorted[j].price;
                break;
            }
        }
    }
    for (int i = 0; i < PRICE_RING_SLOTS; i++) {
        int64_t st = chart_window_start + (int64_t)i * 15 * 60 + 450;
        chart_q[i] = NAN;
        for (int j = 0; j < slot_count; j++) {
            if (sorted[j].starts_at <= st && st < sorted[j].ends_at) {
                chart_q[i] = sorted[j].price;
                break;
            }
        }
    }

    /* Hourly means over 4 quarters; a bar is available only if all 4 exist. */
    double hourly[PRICE_BAR_COUNT];
    bool hourly_avail[PRICE_BAR_COUNT];
    for (int b = 0; b < PRICE_BAR_COUNT; b++) {
        double sum = 0.0;
        bool ok = true;
        for (int k = 0; k < 4; k++) {
            double q = chart_q[b * 4 + k];
            if (isnan(q)) {
                ok = false;
                break;
            }
            sum += q;
        }
        hourly_avail[b] = ok;
        hourly[b] = ok ? sum / 4.0 : 0.0;
    }

    for (int b = 0; b < PRICE_BAR_COUNT; b++) {
        float v = (float)(hourly[b] / 50.0);
        if (v < 0.0f)
            v = 0.0f;
        if (v > 1.0f)
            v = 1.0f;
        out->bars[b] = v;
        out->bar_prices[b] = (float)hourly[b];
        out->bar_available[b] = hourly_avail[b];
    }
    for (int i = 0; i < PRICE_RING_SLOTS; i++) {
        out->slot_available[i] = !isnan(ring_q[i]);
        out->ring_prices[i] = isnan(ring_q[i]) ? 0.0f : (float)ring_q[i];
    }

    /* Time labels: every 2nd hour, "TOMORROW" when the window crosses midnight. */
    struct tm chart_start_local;
    epoch_to_local_tm(chart_window_start, &chart_start_local);
    int start_yday = chart_start_local.tm_yday;
    int start_year = chart_start_local.tm_year;
    for (int i = 0; i < PRICE_BAR_COUNT; i++) {
        if (i % 2 == 0) {
            struct tm t;
            epoch_to_local_tm(chart_window_start + (int64_t)i * 3600, &t);
            snprintf(out->time_labels[i], sizeof(out->time_labels[i]), "%02d", t.tm_hour);
        } else {
            out->time_labels[i][0] = '\0';
        }
    }
    int tomorrow_index = -1;
    for (int i = 1; i < PRICE_BAR_COUNT; i++) {
        struct tm t;
        epoch_to_local_tm(chart_window_start + (int64_t)i * 3600, &t);
        if (t.tm_yday != start_yday || t.tm_year != start_year) {
            tomorrow_index = i;
            break;
        }
    }
    if (tomorrow_index >= 0) {
        for (int i = 0; i < PRICE_BAR_COUNT; i++) {
            int diff = i - tomorrow_index;
            if (diff < 0)
                diff = -diff;
            if (diff < 3)
                out->time_labels[i][0] = '\0';
        }
        snprintf(out->time_labels[tomorrow_index], sizeof(out->time_labels[tomorrow_index]),
                 "TOMORROW");
    }

    /* Ring + now angles (0° = 12 o'clock, clockwise). */
    struct tm ring_local;
    epoch_to_local_tm(ring_window_start, &ring_local);
    float ring_start_angle = (float)(ring_local.tm_hour % 12) * 30.0f +
                             (float)ring_local.tm_min * 0.5f;
    float now_angle = ring_start_angle + (float)(now - ring_window_start) / 120.0f;
    out->ring_start_angle_degrees = ring_start_angle;
    out->now_angle_degrees = now_angle;

    snprintf(out->current_price, sizeof(out->current_price), "%.1f c/kWh", current->price);

    struct tm s_local, e_local;
    epoch_to_local_tm(current->starts_at, &s_local);
    epoch_to_local_tm(current->ends_at, &e_local);
    snprintf(out->current_period, sizeof(out->current_period), "%02d:%02d" ENDASH "%02d:%02d",
             s_local.tm_hour, s_local.tm_min, e_local.tm_hour, e_local.tm_min);

    out->window_start = chart_window_start;

    free(sorted);
    return true;
}

int prices_current_bar_index(int64_t window_start, int64_t now)
{
    int64_t elapsed = now - window_start;
    if (elapsed < 0)
        elapsed = 0;
    if (elapsed >= 12 * 3600)
        return -1;
    return (int)(elapsed / 3600);
}

int prices_sample_slots(int64_t now, price_slot_t *out, int max_count)
{
    if (!out || max_count < 2)
        return 0;
    /* Span [now-2h, now+14h] aligned to 15-minute boundaries. */
    int64_t start = (now / 900) * 900 - 2 * 3600;
    int n = 0;
    for (int64_t t = start; t < now + 14 * 3600 && n < max_count; t += 900) {
        out[n].starts_at = t;
        out[n].ends_at = t + 900;
        /* Smooth curve: base + two sine waves, range roughly -5..60 c/kWh so
         * every colour band appears. */
        double x = (double)(t - start) / 3600.0;
        double p = 20.0 + 18.0 * sin(x * 0.9) + 12.0 * sin(x * 2.3 + 1.0) + 8.0 * sin(x * 5.1);
        if (p < -4.0)
            p = -4.0;
        if (p > 60.0)
            p = 60.0;
        out[n].price = p;
        n++;
    }
    return n;
}