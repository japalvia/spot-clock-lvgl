/* Display + input bring-up, isolated so the rest of the app is driver-agnostic.
 * Host: SDL2 window + keyboard/mouse.  Raspberry Pi: /dev/fb0 + evdev.
 */
#ifndef SPOT_CLOCK_PLATFORM_H
#define SPOT_CLOCK_PLATFORM_H

#include "lvgl.h"

#define SPOT_CLOCK_WIDTH 1024
#define SPOT_CLOCK_HEIGHT 600

/* Call after lv_init(). Returns 0 on success, non-zero on failure. */
int platform_init(void);

/* The keyboard input device (host/SDL only), or NULL when there is no
 * keyboard (e.g. Raspberry Pi fbdev/evdev kiosk). Used to listen for the
 * 'q' / Esc quit key. */
lv_indev_t *platform_keyboard(void);

#endif /* SPOT_CLOCK_PLATFORM_H */