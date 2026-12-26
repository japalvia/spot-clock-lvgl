/* The 600x600 price-ring clock dial (left side of the window).
 * Custom-drawn with the LVGL v9 draw API: 48 annulus segments for the price
 * ring, hour/minute ticks, a white "now" needle, hour+minute hands and a
 * centre dot. Hour numbers are child lv_label widgets so they sit on top.
 */
#ifndef SPOT_CLOCK_UI_CLOCK_H
#define SPOT_CLOCK_UI_CLOCK_H

#include "lvgl.h"

/* Create the dial on `parent` (positioned at 0,0, 600x600). */
void ui_clock_create(lv_obj_t *parent);

/* Mark the dial dirty so its hands / ring are redrawn. */
void ui_clock_refresh(void);

#endif /* SPOT_CLOCK_UI_CLOCK_H */