#include "ui_clock.h"

#include "app.h"
#include "fonts/fonts.h"
#include "prices.h"

#include <math.h>
#include <stdio.h>
#include <time.h>

#define DIAL_SIZE 600
#define DIAL_CX 300.0f
#define DIAL_CY 300.0f

#define RING_OUTER_R 264
#define RING_INNER_R 228
#define RING_WIDTH (RING_OUTER_R - RING_INNER_R) /* 36 */
#define SEG_DEG 7.5f /* 48 segments over 360° */

#define TICK_R 216.0f /* 0.36 * dial */
#define NOW_R 246.0f  /* 0.41 * dial */
#define HOUR_HAND_LEN 168.0f  /* 0.28 * dial */
#define MIN_HAND_LEN 220.2f   /* 0.367 * dial */
#define NUMBER_R 180.0f       /* hour-number radius */

#define DEG2RAD 0.017453292519943295f

static lv_obj_t *s_dial;

/* Reference angle: 0° = 12 o'clock, increasing clockwise. */
static float pt_x(float r, float deg) { return DIAL_CX + r * sinf(deg * DEG2RAD); }
static float pt_y(float r, float deg) { return DIAL_CY - r * cosf(deg * DEG2RAD); }

/* Reference angle -> LVGL arc angle (LVGL: 0° = 3 o'clock, clockwise).
 *
 * LVGL's arc renderer only accepts angles in [0, 360): the SW angle mask
 * clamps negatives to 0 and lv_draw_arc_get_area() derives the bounding
 * quadrant from int-angle/90, so a negative angle lands in the wrong
 * quadrant and the arc gets clipped to a stray square.  Normalize into
 * [0, 360) here; the mask handles the wrap-around (end < start) case. */
static float ref_to_lvgl(float deg) {
    float a = deg - 90.0f;
    while (a < 0.0f)
        a += 360.0f;
    while (a >= 360.0f)
        a -= 360.0f;
    return a;
}

static void draw_radial(lv_layer_t *layer, float deg, float r1, float r2, int width,
                        lv_color_t color)
{
    lv_draw_line_dsc_t dsc;
    lv_draw_line_dsc_init(&dsc);
    dsc.base.layer = layer;
    dsc.p1.x = pt_x(r1, deg);
    dsc.p1.y = pt_y(r1, deg);
    dsc.p2.x = pt_x(r2, deg);
    dsc.p2.y = pt_y(r2, deg);
    dsc.color = color;
    dsc.width = width;
    dsc.round_start = 1;
    dsc.round_end = 1;
    lv_draw_line(layer, &dsc);
}

static void draw_hand(lv_layer_t *layer, float deg, float length, int width,
                      lv_color_t color)
{
    /* Rounded-end capsule: the round caps extend width/2 past each endpoint,
     * so stop the line short to hit the intended overall length exactly. */
    float reach = length - width / 2.0f;
    lv_draw_line_dsc_t dsc;
    lv_draw_line_dsc_init(&dsc);
    dsc.base.layer = layer;
    dsc.p1.x = DIAL_CX;
    dsc.p1.y = DIAL_CY;
    dsc.p2.x = pt_x(reach, deg);
    dsc.p2.y = pt_y(reach, deg);
    dsc.color = color;
    dsc.width = width;
    dsc.round_start = 1;
    dsc.round_end = 1;
    lv_draw_line(layer, &dsc);
}

static void dial_draw_cb(lv_event_t *e)
{
    lv_layer_t *layer = lv_event_get_layer(e);
    if (!layer)
        return;

    const chart_data_t *chart = g_app.have_chart ? &g_app.chart : NULL;

    /* --- price ring (48 annulus segments) --- */
    if (chart) {
        for (int i = 0; i < PRICE_RING_SLOTS; i++) {
            if (!chart->slot_available[i])
                continue;
            float a0 = chart->ring_start_angle_degrees + i * SEG_DEG;
            float a1 = a0 + SEG_DEG;
            lv_draw_arc_dsc_t dsc;
            lv_draw_arc_dsc_init(&dsc);
            dsc.base.layer = layer;
            dsc.center.x = (lv_coord_t)DIAL_CX;
            dsc.center.y = (lv_coord_t)DIAL_CY;
            dsc.radius = RING_OUTER_R;
            dsc.width = RING_WIDTH;
            dsc.start_angle = ref_to_lvgl(a0);
            dsc.end_angle = ref_to_lvgl(a1);
            dsc.color = lv_color_hex(price_color_rgb(chart->ring_prices[i]));
            dsc.opa = LV_OPA_COVER;
            lv_draw_arc(layer, &dsc);
        }
        /* Thin dark separators between segments (matches the 1px wedge stroke).
         * The SW arc renderer truncates segment angles to whole degrees
         * (lv_draw_sw_arc.c casts start/end to int32), so the rendered colour
         * boundary between two slots lands on the integer LVGL angle below the
         * boundary's exact angle.  Draw each separator at that same quantized
         * angle: at the exact float angle the line drifts up to ~1 deg away
         * from the boundary it separates (~4 px at ring radius). */
        lv_color_t sep = lv_color_hex(0x101214);
        for (int i = 0; i < PRICE_RING_SLOTS; i++) {
            float a = chart->ring_start_angle_degrees + i * SEG_DEG;
            float a_q = (float)(int32_t)ref_to_lvgl(a) + 90.0f;
            draw_radial(layer, a_q, RING_INNER_R - 1, RING_OUTER_R + 1, 1, sep);
        }
        /* white "now" needle */
        draw_radial(layer, chart->now_angle_degrees, NOW_R - 11, NOW_R + 11, 4,
                    lv_color_hex(0xffffff));
    }

    /* --- ticks (major every 4th) --- */
    for (int i = 0; i < 48; i++) {
        float deg = i * SEG_DEG;
        bool major = (i % 4) == 0;
        float half = major ? 8.0f : 4.0f; /* 16px / 8px long */
        int w = major ? 2 : 1;
        lv_color_t c = lv_color_hex(major ? 0xb8bec7 : 0x69727c);
        draw_radial(layer, deg, TICK_R - half, TICK_R + half, w, c);
    }

    /* --- hands (from current local time) --- */
    time_t t = time(NULL);
    struct tm tm_local;
    localtime_r(&t, &tm_local);
    float minutes = (float)tm_local.tm_min + (float)tm_local.tm_sec / 60.0f;
    float hours = (float)(tm_local.tm_hour % 12) + minutes / 60.0f;
    float hour_angle = hours * 30.0f;
    float minute_angle = minutes * 6.0f;
    draw_hand(layer, hour_angle, HOUR_HAND_LEN, 10, lv_color_hex(0xe8eaed));
    draw_hand(layer, minute_angle, MIN_HAND_LEN, 6, lv_color_hex(0x58c9a7));

    /* --- centre dot --- */
    lv_draw_rect_dsc_t dot;
    lv_draw_rect_dsc_init(&dot);
    dot.base.layer = layer;
    dot.radius = 9;
    dot.bg_color = lv_color_hex(0xe8eaed);
    dot.bg_opa = LV_OPA_COVER;
    lv_area_t area;
    area.x1 = (lv_coord_t)DIAL_CX - 9;
    area.y1 = (lv_coord_t)DIAL_CY - 9;
    area.x2 = (lv_coord_t)DIAL_CX + 9;
    area.y2 = (lv_coord_t)DIAL_CY + 9;
    lv_draw_rect(layer, &dot, &area);
}

void ui_clock_create(lv_obj_t *parent)
{
    s_dial = lv_obj_create(parent);
    lv_obj_set_size(s_dial, DIAL_SIZE, DIAL_SIZE);
    lv_obj_set_pos(s_dial, 0, 0);
    lv_obj_set_style_bg_opa(s_dial, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(s_dial, 0, 0);
    lv_obj_set_style_pad_all(s_dial, 0, 0);
    lv_obj_set_scrollable(s_dial, false);
    lv_obj_add_event_cb(s_dial, dial_draw_cb, LV_EVENT_DRAW_MAIN, NULL);

    /* Hour numbers 12,1..11 on a circle of radius NUMBER_R (children => on top
     * of the hands). */
    static const char *nums[12] = {"12", "1", "2",  "3",  "4",  "5",
                                   "6",  "7", "8",  "9",  "10", "11"};
    lv_obj_t *labels[12];
    for (int h = 0; h < 12; h++) {
        lv_obj_t *label = lv_label_create(s_dial);
        lv_label_set_text(label, nums[h]);
        lv_obj_set_style_text_font(label, &lv_font_spot_30, 0);
        lv_obj_set_style_text_color(label, lv_color_hex(0xe8eaed), 0);
        lv_obj_set_size(label, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
        labels[h] = label;
    }
    /* A freshly created object keeps zeroed coords until the first layout, so
     * measuring before that yields 1x1 and puts every label's top-left corner
     * on the hour mark.  Force one layout pass, then centre on the measured
     * size. */
    lv_obj_update_layout(s_dial);
    for (int h = 0; h < 12; h++) {
        float deg = h * 30.0f;
        float cx = pt_x(NUMBER_R, deg);
        float cy = pt_y(NUMBER_R, deg);
        int32_t w = lv_obj_get_width(labels[h]);
        int32_t hgt = lv_obj_get_height(labels[h]);
        lv_obj_set_pos(labels[h], (lv_coord_t)(cx - w / 2.0f),
                       (lv_coord_t)(cy - hgt / 2.0f));
    }
}

void ui_clock_refresh(void)
{
    if (s_dial)
        lv_obj_invalidate(s_dial);
}