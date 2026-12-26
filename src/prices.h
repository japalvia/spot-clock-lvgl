/* Spot-price data model + chart math. Pure C, no LVGL / no network, so it can
 * be unit-tested on the host. Ported 1:1 from spot-clock-slint/src/main.rs
 * (build_chart_data / sample_quarter_prices / current_price_bar_index).
 */
#ifndef SPOT_CLOCK_PRICES_H
#define SPOT_CLOCK_PRICES_H

#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>

#define PRICE_RING_SLOTS 48 /* 12 h * 4 quarter-hour slots on the dial ring */
#define PRICE_BAR_COUNT 12  /* hourly bars over the next 12 hours */
#define PRICE_LEVEL_COUNT 5 /* chart gridlines: 10c..50c */

/* One 15-minute price interval. Timestamps are UTC epoch seconds. */
typedef struct {
    double price;   /* c/kWh */
    int64_t starts_at;
    int64_t ends_at;
} price_slot_t;

/* Everything the UI needs to render one frame. */
typedef struct {
    float bars[PRICE_BAR_COUNT];            /* bar height 0..1 */
    float bar_prices[PRICE_BAR_COUNT];      /* raw c/kWh per bar (0 when unavailable) */
    bool bar_available[PRICE_BAR_COUNT];
    float ring_prices[PRICE_RING_SLOTS];    /* raw c/kWh per ring slot (0 when unavailable) */
    bool slot_available[PRICE_RING_SLOTS];
    char time_labels[PRICE_BAR_COUNT][12];  /* "00".."23", "" or "TOMORROW" */
    char current_price[32];                 /* "40.0 c/kWh" or "Prices unavailable" */
    char current_period[24];                /* "22:45–22:59" (UTF-8 en-dash) */
    int64_t window_start;                   /* chart window start, UTC epoch s */
    float ring_start_angle_degrees;
    float now_angle_degrees;
} chart_data_t;

/* price-color bands (0xRRGGBB). <3 / <6 / <10 / <15 / <=30 / >30 */
uint32_t price_color_rgb(double price);

/* RFC3339 ("2026-12-26T22:45:00.000Z", optional ±HH:MM) -> UTC epoch seconds. */
bool prices_parse_rfc3339(const char *s, int64_t *out_epoch);

/* Build the render model from a (possibly unsorted) slot list at time `now`
 * (UTC epoch s). Returns false when the list does not contain the current
 * interval (mirrors the Rust error path). */
bool prices_build_chart_data(const price_slot_t *slots, int slot_count, int64_t now,
                             chart_data_t *out);

/* Index (0..11) of the bar covering `now` relative to `window_start`, or -1. */
int prices_current_bar_index(int64_t window_start, int64_t now);

/* Earliest of the next local midnight and the next 15:00 EET (UTC epoch s).
 * Mirrors next_price_refresh_at / next_day_window_at in the Rust source. */
int64_t prices_next_price_refresh_at(int64_t now);

/* Start of the local hour window after the one containing `now`
 * (= local_hour_window_start(now) + 1 h), UTC epoch s. */
int64_t prices_next_chart_window_at(int64_t now);

/* Fill `out` with synthetic 15-minute slots spanning [now-2h, now+14h] with a
 * smooth price curve that exercises every colour band. Returns the count.
 * Used for the layout demo and for tests (no network required). */
int prices_sample_slots(int64_t now, price_slot_t *out, int max_count);

#endif /* SPOT_CLOCK_PRICES_H */