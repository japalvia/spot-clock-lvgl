/* The right-hand information panel: heading, current price + period, the
 * "NEXT 12 HOURS" bar chart (custom drawn), time labels, the price-range
 * legend and the close (×) button.
 */
#ifndef SPOT_CLOCK_UI_PANEL_H
#define SPOT_CLOCK_UI_PANEL_H

#include "lvgl.h"

/* Create the panel widgets on `parent`. */
void ui_panel_create(lv_obj_t *parent);

/* Pull the latest chart data from g_app into the dynamic labels and mark the
 * chart + labels dirty. Call after g_app.chart / current_bar_index change. */
void ui_panel_refresh(void);

/* Force a specific price text (e.g. "Loading prices…" / "Prices unavailable"). */
void ui_panel_set_price(const char *text);

#endif /* SPOT_CLOCK_UI_PANEL_H */