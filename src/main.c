/* spot-clock-lvgl — LVGL port of the Finnish electricity spot-price clock.
 *
 * Minimal scaffold: initializes LVGL, opens the target display (SDL2 window
 * on the host, /dev/fb0 on the Raspberry Pi) and runs the LVGL timer loop.
 * The full clock/price UI is layered on top of this in later steps.
 */

#include <stdio.h>
#include <unistd.h>

#include "lvgl.h"

#define SPOT_CLOCK_WIDTH  1024
#define SPOT_CLOCK_HEIGHT 600

static lv_display_t *create_display(void)
{
#if defined(SPOT_CLOCK_PI)
    lv_display_t *disp = lv_linux_fbdev_create();
    if (disp != NULL) {
        lv_linux_fbdev_set_file(disp, "/dev/fb0");
    }
    return disp;
#else
    return lv_sdl_window_create(SPOT_CLOCK_WIDTH, SPOT_CLOCK_HEIGHT);
#endif
}

int main(void)
{
    lv_init();

    lv_display_t *disp = create_display();
    if (disp == NULL) {
        fprintf(stderr, "failed to create display\n");
        return 1;
    }

    /* Placeholder screen so we can confirm rendering works. */
    lv_obj_t *scr = lv_screen_active();
    lv_obj_set_style_bg_color(scr, lv_color_hex(0x101214), 0);

    lv_obj_t *title = lv_label_create(scr);
    lv_label_set_text(title, "spot-clock-lvgl\nLVGL port scaffold");
    lv_obj_set_style_text_color(title, lv_color_hex(0xe8eaed), 0);
    lv_obj_set_style_text_align(title, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_center(title);

    while (1) {
        uint32_t wait_ms = lv_timer_handler();
        if (wait_ms == LV_NO_TIMER_READY || wait_ms > 20) {
            wait_ms = 20;
        }
        if (wait_ms < 1) {
            wait_ms = 1;
        }
        usleep(wait_ms * 1000);
    }

    return 0;
}