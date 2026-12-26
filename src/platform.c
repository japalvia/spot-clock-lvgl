#include "platform.h"

#include <stdio.h>

#if defined(SPOT_CLOCK_PI)
#include <fcntl.h>
#include <linux/input.h>
#include <linux/vt.h>
#include <signal.h>
#include <stdlib.h>
#include <sys/ioctl.h>
#include <unistd.h>

#include "lvgl.h"

/* ------------------------------------------------------------------ */
/* Console cursor suppression + clean hand-back                        */
/*                                                                     */
/* The kernel console (fbcon) paints its blinking cursor into /dev/fb0 */
/* on the active VT, so it shows through whatever the app draws. Claim */
/* the console VT and hide the cursor while the app runs; on exit,     */
/* clear the screen so the frozen UI does not linger over the login    */
/* console (there is no other way to clear it before someone logs in). */
/* ------------------------------------------------------------------ */

static int s_vt_fd = -1; /* kept open for the process lifetime */

/* Clear the screen, home the cursor and make it visible again. Uses only
 * write(), so it is safe to call from a signal handler. fbcon repaints
 * the VT buffer on the clear, wiping the last UI frame from the display. */
static void vt_restore_console(void)
{
    static const char restore[] = "\033[2J\033[H\033[?25h";
    if (s_vt_fd >= 0)
        write(s_vt_fd, restore, sizeof(restore) - 1);
}

/* Die with the default disposition, but hand the console back first so a
 * crash / SIGTERM / Ctrl-C does not leave the frozen UI on screen. */
static void vt_on_signal(int sig)
{
    vt_restore_console();
    signal(sig, SIG_DFL);
    raise(sig);
}

static void vt_hide_console_cursor(void)
{
    s_vt_fd = open("/dev/tty1", O_RDWR | O_NOCTTY);
    if (s_vt_fd < 0)
        return; /* no console or no permission: keep running regardless */

    /* Make sure the physical display shows tty1 (chvt 1 equivalent). */
    if (ioctl(s_vt_fd, VT_ACTIVATE, 1) == 0)
        ioctl(s_vt_fd, VT_WAITACTIVE, 1);

    /* Hide the cursor and wipe leftover login-prompt text. */
    static const char hide[] = "\033[?25l\033[2J";
    if (write(s_vt_fd, hide, sizeof(hide) - 1) < 0) {
        close(s_vt_fd);
        s_vt_fd = -1;
        return;
    }
    atexit(vt_restore_console); /* clean hand-back on normal exit */
    signal(SIGINT, vt_on_signal);
    signal(SIGTERM, vt_on_signal);
    signal(SIGHUP, vt_on_signal);
}

/* <linux/input.h> provides no bit-test helper for EVIOCGBIT bitmaps (there is
 * no standard EV_ISSET). The bitmap is an array of longs; on little-endian
 * (ARM) event code n lives at bit n, i.e. word n/(8*sizeof(long)), bit n%... */
#ifndef EV_ISSET
#define EV_ISSET(type, bitmap) \
    (((bitmap)[(type) / (8 * sizeof(long))] >> ((type) % (8 * sizeof(long)))) & 1UL)
#endif

/* Find and bind the first evdev device that looks like a touchscreen/pointer.
 * Best effort: returns 0 even if nothing is found (the kiosk still renders). */
static int init_input_evdev(void)
{
    for (int i = 0; i < 16; i++) {
        char path[32];
        snprintf(path, sizeof(path), "/dev/input/event%d", i);
        int fd = open(path, O_RDONLY | O_NONBLOCK);
        if (fd < 0)
            continue;

        unsigned long evbits[EV_MAX / (8 * sizeof(long)) + 1];
        bool is_pointer = false;
        if (ioctl(fd, EVIOCGBIT(0, sizeof(evbits)), evbits) >= 0) {
            if (EV_ISSET(EV_ABS, evbits)) {
                unsigned long absbits[ABS_CNT / (8 * sizeof(long)) + 1];
                if (ioctl(fd, EVIOCGBIT(EV_ABS, sizeof(absbits)), absbits) >= 0) {
                    if (EV_ISSET(ABS_MT_POSITION_X, absbits) ||
                        EV_ISSET(ABS_X, absbits))
                        is_pointer = true;
                }
            }
            if (EV_ISSET(EV_KEY, evbits)) {
                unsigned long keybits[KEY_MAX / (8 * sizeof(long)) + 1];
                if (ioctl(fd, EVIOCGBIT(EV_KEY, sizeof(keybits)), keybits) >= 0 &&
                    EV_ISSET(BTN_TOUCH, keybits))
                    is_pointer = true;
            }
        }
        close(fd);

        if (is_pointer) {
            lv_indev_t *indev = lv_evdev_create(LV_INDEV_TYPE_POINTER, path);
            if (indev) {
                printf("evdev: bound pointer to %s\n", path);
                return 0;
            }
        }
    }
    printf("evdev: no pointer device found (continuing without input)\n");
    return 0;
}
#endif /* SPOT_CLOCK_PI */

static lv_indev_t *s_keyboard;

int platform_init(void)
{
#if defined(SPOT_CLOCK_PI)
    vt_hide_console_cursor(); /* before drawing anything, kill the console cursor */

    lv_display_t *disp = lv_linux_fbdev_create();
    if (disp == NULL) {
        fprintf(stderr, "failed to create fbdev display\n");
        return 1;
    }
    /* set_file allocates the render buffer and binds /dev/fb0.  On failure the
     * display would have no buffers and render nothing, so stop here instead of
     * running with an invisible UI. */
    if (lv_linux_fbdev_set_file(disp, "/dev/fb0") != LV_RESULT_OK) {
        fprintf(stderr, "failed to initialize /dev/fb0\n");
        return 1;
    }
    init_input_evdev();
#else
    lv_display_t *disp = lv_sdl_window_create(SPOT_CLOCK_WIDTH, SPOT_CLOCK_HEIGHT);
    if (disp == NULL) {
        fprintf(stderr, "failed to create SDL window\n");
        return 1;
    }
    lv_sdl_mouse_create();
    s_keyboard = lv_sdl_keyboard_create();
#endif
    return 0;
}

lv_indev_t *platform_keyboard(void)
{
    return s_keyboard;
}