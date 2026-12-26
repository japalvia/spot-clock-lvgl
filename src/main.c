/* spot-clock-lvgl — a Finnish electricity spot-price ("pörssisähkö") wall
 * clock / kiosk. C + LVGL v9. Port of spot-clock-slint (Slint/Rust).
 *
 * Layout: 1024x600. Left = 600px price-ring clock dial; right = info panel
 * (current price + 12-hour bar chart + legend). Set SPOT_CLOCK_DEMO=1 to run
 * with synthetic prices (no network).
 */

#include "app.h"
#include "lvgl.h"
#include "net.h"
#include "platform.h"
#include "prices.h"
#include "ui_clock.h"
#include "ui_panel.h"

#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

app_t g_app;

/* ------------------------------------------------------------------ */
/* Background price fetcher: stages chart data behind a mutex; the main
/* thread consumes it in tick_cb, so UI draw callbacks never race.      */
/* ------------------------------------------------------------------ */

static pthread_mutex_t g_data_mtx = PTHREAD_MUTEX_INITIALIZER;
static chart_data_t g_staged;
static uint32_t g_staged_gen = 0; /* bumped whenever a new chart is staged */
static volatile bool g_fetch_failed = false;

static void *fetch_thread_fn(void *arg)
{
    (void)arg;
    price_slot_t *slots = NULL;
    int count = 0;
    int64_t next_price_refresh = 0; /* fetch on the first iteration */

    for (;;) {
        int64_t now = (int64_t)time(NULL);

        /* (Re)fetch when we have no cache or a refresh deadline passed.
         * Mirrors the Rust loop: on failure retry at the next hour roll. */
        if (slots == NULL || now >= next_price_refresh) {
            price_slot_t *new_slots = NULL;
            int new_count = 0;
            if (net_fetch_latest_prices(&new_slots, &new_count)) {
                free(slots);
                slots = new_slots;
                count = new_count;
            } else if (slots == NULL) {
                g_fetch_failed = true;
            }
            next_price_refresh = prices_next_price_refresh_at(now);
        }

        /* Rebuild the chart from the cache (also rolls the window hourly). */
        if (slots != NULL) {
            chart_data_t staged;
            int64_t tnow = (int64_t)time(NULL);
            if (prices_build_chart_data(slots, count, tnow, &staged)) {
                pthread_mutex_lock(&g_data_mtx);
                g_staged = staged;
                g_staged_gen++;
                pthread_mutex_unlock(&g_data_mtx);
            }
        }

        /* Sleep until the next local hour roll or the price-refresh deadline. */
        int64_t now2 = (int64_t)time(NULL);
        int64_t next_chart = prices_next_chart_window_at(now2);
        int64_t next = next_chart < next_price_refresh ? next_chart : next_price_refresh;
        int64_t delay = next - (int64_t)time(NULL);
        if (delay < 1)
            delay = 1;
        sleep((unsigned)delay);
    }
    return NULL;
}

/* ------------------------------------------------------------------ */
/* Main-thread timers                                                  */
/* ------------------------------------------------------------------ */

static uint32_t s_last_gen = 0;
static bool s_shown_unavailable = false;

static void tick_cb(lv_timer_t *timer)
{
    (void)timer;
    bool changed = false;

    /* Pick up a freshly staged chart from the fetch thread. */
    pthread_mutex_lock(&g_data_mtx);
    uint32_t gen = g_staged_gen;
    if (gen != s_last_gen) {
        g_app.chart = g_staged;
        g_app.have_chart = true;
        s_last_gen = gen;
        changed = true;
    }
    pthread_mutex_unlock(&g_data_mtx);

    /* Surface a failed first fetch once. */
    if (!g_app.have_chart && g_fetch_failed && !s_shown_unavailable) {
        ui_panel_set_price("Prices unavailable");
        s_shown_unavailable = true;
    }

    /* Keep the current-hour marker in sync with the wall clock. */
    if (g_app.have_chart) {
        int64_t now = (int64_t)time(NULL);
        int idx = prices_current_bar_index(g_app.chart.window_start, now);
        if (idx != g_app.current_bar_index) {
            g_app.current_bar_index = idx;
            changed = true;
        }
    }

    if (changed) {
        ui_panel_refresh();
        ui_clock_refresh();
    }
}

static void hands_cb(lv_timer_t *timer)
{
    (void)timer;
    ui_clock_refresh(); /* redraw hands (minute hand creeps) */
}

/* ------------------------------------------------------------------ */
/* Quit key (host/SDL keyboard only)                                   */
/* ------------------------------------------------------------------ */

static void key_cb(lv_event_t *e)
{
    (void)e;
    uint32_t key = lv_indev_get_key(lv_indev_active());
    if (key == 'q' || key == 'Q' || key == LV_KEY_ESC)
        g_app.quit = true;
}

/* ------------------------------------------------------------------ */

static void setup_demo(void)
{
    int64_t now = (int64_t)time(NULL);
    g_app.slot_count = prices_sample_slots(now, g_app.slots, APP_MAX_SLOTS);
    if (g_app.slot_count > 0 &&
        prices_build_chart_data(g_app.slots, g_app.slot_count, now, &g_app.chart)) {
        g_app.have_chart = true;
        g_app.current_bar_index = prices_current_bar_index(g_app.chart.window_start, now);
    }
}

int main(int argc, char **argv)
{
    (void)argc;
    (void)argv;

    lv_init();
    if (platform_init() != 0)
        return 1;

    lv_obj_t *screen = lv_screen_active();
    lv_obj_set_style_bg_color(screen, lv_color_hex(0x101214), 0);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, 0);

    ui_clock_create(screen);
    ui_panel_create(screen);

    lv_indev_t *kb = platform_keyboard();
    if (kb)
        lv_indev_add_event_cb(kb, key_cb, LV_EVENT_KEY, NULL);

    const char *demo = getenv("SPOT_CLOCK_DEMO");
    if (demo && demo[0] == '1') {
        setup_demo();
        ui_panel_refresh();
        ui_clock_refresh();
    } else {
        net_init();
        pthread_t th;
        if (pthread_create(&th, NULL, fetch_thread_fn, NULL) == 0)
            pthread_detach(th);
    }

    lv_timer_create(tick_cb, 1000, NULL);
    lv_timer_create(hands_cb, 10000, NULL);

    while (!g_app.quit) {
        uint32_t wait = lv_timer_handler();
        if (wait < 1)
            wait = 1;
        if (wait > 20)
            wait = 20;
        usleep(wait * 1000);
    }
    return 0;
}