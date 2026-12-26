#include "ui_panel.h"

#include "app.h"
#include "fonts/fonts.h"
#include "prices.h"

#include <stdio.h>
#include <string.h>

#define ENDASH "\xe2\x80\x93"
#define TIMES "\xc3\x97" /* × (U+00D7) for the close button */

/* Chart geometry (screen coords). */
#define CHART_X 630
#define CHART_Y 218
#define CHART_W 360
#define CHART_H 264
#define CHART_BASELINE (CHART_Y + CHART_H - 5) /* 477 */
#define PLOT_X (CHART_X + 36)                  /* 666 */
#define PLOT_W (CHART_W - 36)                  /* 324 */
#define PLOT_H (CHART_H - 5)                   /* 259 */

static lv_obj_t *s_price_label;
static lv_obj_t *s_period_label;
static lv_obj_t *s_time_labels[PRICE_BAR_COUNT];
static lv_obj_t *s_chart;

static void close_cb(lv_event_t *e)
{
    (void)e;
    g_app.quit = true;
}

/* --- chart custom draw ---------------------------------------------------- */

static void chart_draw_cb(lv_event_t *e)
{
    lv_layer_t *layer = lv_event_get_layer(e);
    if (!layer)
        return;

    /* background */
    lv_draw_rect_dsc_t bg;
    lv_draw_rect_dsc_init(&bg);
    bg.base.layer = layer;
    bg.radius = 4;
    bg.bg_color = lv_color_hex(0x191e22);
    bg.bg_opa = LV_OPA_COVER;
    lv_area_t a;
    a.x1 = CHART_X;
    a.y1 = CHART_Y;
    a.x2 = CHART_X + CHART_W - 1;
    a.y2 = CHART_Y + CHART_H - 1;
    lv_draw_rect(layer, &bg, &a);

    const chart_data_t *chart = g_app.have_chart ? &g_app.chart : NULL;
    if (!chart)
        return;

    /* gridlines at 20%..100% */
    lv_draw_rect_dsc_t grid;
    lv_draw_rect_dsc_init(&grid);
    grid.base.layer = layer;
    grid.bg_color = lv_color_hex(0x42494f);
    grid.bg_opa = LV_OPA_COVER;
    for (int lev = 1; lev <= PRICE_LEVEL_COUNT; lev++) {
        float pos = lev * 0.2f;
        int32_t y = CHART_BASELINE - (int32_t)(PLOT_H * pos) - 1; /* −h/2 for 1px line */
        a.x1 = PLOT_X;
        a.y1 = y;
        a.x2 = PLOT_X + PLOT_W - 1;
        a.y2 = y;
        lv_draw_rect(layer, &grid, &a);
    }

    /* bars */
    for (int i = 0; i < PRICE_BAR_COUNT; i++) {
        if (!chart->bar_available[i])
            continue;
        float bar_w = PLOT_W * 0.72f / PRICE_BAR_COUNT;
        float x = PLOT_X + (PLOT_W * (float)i / PRICE_BAR_COUNT) +
                  PLOT_W * 0.14f / PRICE_BAR_COUNT;
        float h = PLOT_H * chart->bars[i];
        lv_draw_rect_dsc_t bar;
        lv_draw_rect_dsc_init(&bar);
        bar.base.layer = layer;
        bar.radius = 2;
        bar.bg_color = lv_color_hex(price_color_rgb(chart->bar_prices[i]));
        bar.bg_opa = LV_OPA_COVER;
        a.x1 = (lv_coord_t)x;
        a.y1 = CHART_BASELINE - (lv_coord_t)h;
        a.x2 = (lv_coord_t)(x + bar_w) - 1;
        a.y2 = CHART_BASELINE - 1;
        lv_draw_rect(layer, &bar, &a);
    }

    /* current-hour marker (centred on the current bar) */
    int idx = g_app.current_bar_index;
    if (idx >= 0 && idx < PRICE_BAR_COUNT) {
        float bar_w = PLOT_W * 0.72f / PRICE_BAR_COUNT;
        float bar_x = PLOT_X + (PLOT_W * (float)idx / PRICE_BAR_COUNT) +
                      PLOT_W * 0.14f / PRICE_BAR_COUNT;
        float center = bar_x + bar_w / 2.0f;
        float mw = PLOT_W * 0.5f / 24.0f;
        lv_draw_rect_dsc_t mk;
        lv_draw_rect_dsc_init(&mk);
        mk.base.layer = layer;
        mk.radius = 1;
        mk.bg_color = lv_color_hex(0xe8eaed);
        mk.bg_opa = LV_OPA_COVER;
        a.x1 = (lv_coord_t)(center - mw / 2.0f);
        a.y1 = CHART_Y + CHART_H - 3;
        a.x2 = (lv_coord_t)(center + mw / 2.0f) - 1;
        a.y2 = CHART_Y + CHART_H - 1;
        lv_draw_rect(layer, &mk, &a);
    }
}

/* --- construction --------------------------------------------------------- */

static lv_obj_t *make_label(lv_obj_t *parent, const char *text, const lv_font_t *font,
                            lv_color_t color, lv_coord_t x, lv_coord_t y)
{
    lv_obj_t *l = lv_label_create(parent);
    lv_label_set_text(l, text);
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, color, 0);
    lv_obj_set_pos(l, x, y);
    return l;
}

void ui_panel_create(lv_obj_t *parent)
{
    lv_color_t dim = lv_color_hex(0x9aa5b1);
    lv_color_t bright = lv_color_hex(0xe8eaed);

    make_label(parent, "NOW - CURRENT SPOT PRICE", &lv_font_spot_18, dim, 630, 90);
    s_price_label = make_label(parent, "Loading prices\xe2\x80\xa6", &lv_font_spot_34,
                               bright, 630, 120);
    s_period_label = make_label(parent, "", &lv_font_spot_16, dim, 630, 166);
    make_label(parent, "NEXT 12 HOURS", &lv_font_spot_12, dim, 630, 190);

    /* chart */
    s_chart = lv_obj_create(parent);
    lv_obj_set_size(s_chart, CHART_W, CHART_H);
    lv_obj_set_pos(s_chart, CHART_X, CHART_Y);
    lv_obj_set_style_bg_opa(s_chart, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(s_chart, 0, 0);
    lv_obj_set_style_pad_all(s_chart, 0, 0);
    lv_obj_set_scrollable(s_chart, false);
    lv_obj_add_event_cb(s_chart, chart_draw_cb, LV_EVENT_DRAW_MAIN, NULL);

    /* level labels (right-aligned, vertically centred on each gridline) */
    lv_obj_t *level_labels[PRICE_LEVEL_COUNT];
    for (int lev = 1; lev <= PRICE_LEVEL_COUNT; lev++) {
        char txt[8];
        snprintf(txt, sizeof(txt), "%dc", lev * 10);
        lv_obj_t *l = make_label(parent, txt, &lv_font_spot_10, dim, 0, 0);
        lv_obj_set_size(l, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
        level_labels[lev - 1] = l;
    }
    /* A freshly created object keeps zeroed coords until the first layout, so
     * measuring before that yields 1x1 and misplaces every label.  Force one
     * layout pass, then centre on the measured size. */
    lv_obj_update_layout(parent);
    for (int lev = 1; lev <= PRICE_LEVEL_COUNT; lev++) {
        float pos = lev * 0.2f;
        lv_obj_t *l = level_labels[lev - 1];
        int32_t w = lv_obj_get_width(l);
        int32_t h = lv_obj_get_height(l);
        lv_coord_t y_center = CHART_BASELINE - (lv_coord_t)(PLOT_H * pos);
        lv_obj_set_pos(l, PLOT_X - 4 - w, y_center - h / 2);
    }

    /* time labels below the chart */
    for (int i = 0; i < PRICE_BAR_COUNT; i++) {
        lv_obj_t *l = lv_label_create(parent);
        lv_obj_set_style_text_color(l, dim, 0);
        lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
        float box_w = 26;
        lv_obj_set_size(l, (lv_coord_t)box_w, 14);
        float x = PLOT_X + PLOT_W * (float)(i + 0.5) / PRICE_BAR_COUNT - box_w / 2.0f;
        lv_obj_set_pos(l, (lv_coord_t)x, CHART_Y + CHART_H + 8);
        s_time_labels[i] = l;
    }

    make_label(parent, "PRICE RANGE (c/kWh)", &lv_font_spot_12, dim, 630, 522);

    /* legend: 6 swatches + labels */
    static const double legend_prices[6] = {1, 4, 8, 12, 20, 31};
    static const char *legend_labels[6] = {
        "<3", "3" ENDASH "6", "6" ENDASH "10", "10" ENDASH "15", "15" ENDASH "30", ">30"};
    for (int i = 0; i < 6; i++) {
        lv_coord_t x = 630 + 60 * i;
        lv_obj_t *sw = lv_obj_create(parent);
        lv_obj_set_size(sw, 12, 12);
        lv_obj_set_pos(sw, x, 548);
        lv_obj_set_style_bg_color(sw, lv_color_hex(price_color_rgb(legend_prices[i])), 0);
        lv_obj_set_style_bg_opa(sw, LV_OPA_COVER, 0);
        lv_obj_set_style_radius(sw, 2, 0);
        lv_obj_set_style_border_width(sw, 0, 0);
        lv_obj_set_scrollable(sw, false);

        lv_obj_t *l = make_label(parent, legend_labels[i], &lv_font_spot_11, dim, x + 16,
                                 545);
        lv_obj_set_size(l, 44, 18);
        lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    }

    /* close button (top-right) */
    lv_obj_t *close = lv_obj_create(parent);
    lv_obj_set_size(close, 40, 34);
    lv_obj_set_pos(close, 1024 - 40, 0);
    lv_obj_set_style_bg_opa(close, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(close, 0, 0);
    lv_obj_set_style_pad_all(close, 0, 0);
    lv_obj_set_clickable(close, true);
    lv_obj_set_scrollable(close, false);
    lv_obj_add_event_cb(close, close_cb, LV_EVENT_CLICKED, NULL);
    lv_obj_t *xl = make_label(close, TIMES, &lv_font_spot_20, dim, 0, 0);
    lv_obj_center(xl);
}

void ui_panel_set_price(const char *text)
{
    if (s_price_label && text)
        lv_label_set_text(s_price_label, text);
}

void ui_panel_refresh(void)
{
    if (!g_app.have_chart)
        return;
    const chart_data_t *c = &g_app.chart;
    lv_label_set_text(s_price_label, c->current_price);
    lv_label_set_text(s_period_label, c->current_period);
    for (int i = 0; i < PRICE_BAR_COUNT; i++) {
        const char *t = c->time_labels[i];
        lv_label_set_text(s_time_labels[i], t);
        const lv_font_t *f = (strcmp(t, "TOMORROW") == 0) ? &lv_font_spot_10
                                                          : &lv_font_spot_12;
        lv_obj_set_style_text_font(s_time_labels[i], f, 0);
    }
    lv_obj_invalidate(s_chart);
    for (int i = 0; i < PRICE_BAR_COUNT; i++)
        lv_obj_invalidate(s_time_labels[i]);
}