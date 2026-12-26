/* Shared application state. Owned and mutated by the main thread only
 * (the background fetch thread stages results behind a mutex in main.c and
 * the UI is refreshed from the main thread, so the draw callbacks never race).
 */
#ifndef SPOT_CLOCK_APP_H
#define SPOT_CLOCK_APP_H

#include "prices.h"
#include <stdbool.h>

#define APP_MAX_SLOTS 512

typedef struct {
    chart_data_t chart;     /* render model; meaningful when have_chart */
    bool have_chart;        /* false -> draw dial without the price ring */
    int current_bar_index;  /* 0..11, or -1 when unknown */

    bool quit;              /* set by the quit action (q key / close button) */

    price_slot_t slots[APP_MAX_SLOTS]; /* cached price slots (main thread) */
    int slot_count;
} app_t;

extern app_t g_app;

#endif /* SPOT_CLOCK_APP_H */