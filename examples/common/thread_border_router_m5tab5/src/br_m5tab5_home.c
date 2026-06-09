/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: CC0-1.0
 *
 */

#include "br_m5tab5_home.h"
#include "br_m5tab5_clock.h"
#include "br_m5tab5_common.h"
#include "br_m5tab5_screen_dimming.h"
#include "br_m5tab5_theme.h"

#include "esp_check.h"
#include "esp_heap_caps.h"
#include "esp_log.h"

#include <math.h>
#include <stdio.h>
#include <time.h>

/* A fixed, centered square canvas holds the mesh. Being centered + fixed-size it needs no rebuild on
 * rotation: 380 < 720 (the short screen edge in either orientation), so it always fits. */
#define MESH_CANVAS_SZ 380
#define MESH_NODE_RING 160 /* device-node radius from center */
#define MESH_NODE_R 8
#define MESH_MAX_NODES 12
#define MESH_TICK_MS 200 /* ~5 fps "breathing" — gentle and light */
#define MESH_PI 3.14159265f

static lv_obj_t *s_root = NULL;
static lv_obj_t *s_canvas = NULL;
static uint8_t *s_canvas_buf = NULL;
static lv_obj_t *s_clock_label = NULL;
static lv_obj_t *s_date_label = NULL;
static lv_obj_t *s_health_label = NULL;
static lv_timer_t *s_timer = NULL;

static int s_node_count = 6; /* placeholder count so the mesh is visible; the data layer sets the real
                                connected-device count in a later phase */
static uint32_t s_phase = 0;
static bool s_active = false;
static int s_last_min = -1;

static void mesh_draw(void)
{
    if (!s_canvas) {
        return;
    }
    lv_canvas_fill_bg(s_canvas, BR_THEME_BG, LV_OPA_COVER);

    lv_layer_t layer;
    lv_canvas_init_layer(s_canvas, &layer);

    const int cx = MESH_CANVAS_SZ / 2;
    const int cy = MESH_CANVAS_SZ / 2;
    int n = s_node_count;
    if (n > MESH_MAX_NODES) {
        n = MESH_MAX_NODES;
    }

    for (int i = 0; i < n; i++) {
        float ang = (2.0f * MESH_PI * i) / n - MESH_PI / 2.0f;
        int nx = cx + (int)(MESH_NODE_RING * cosf(ang));
        int ny = cy + (int)(MESH_NODE_RING * sinf(ang));
        float b = 0.5f + 0.5f * sinf((float)s_phase * 0.35f + (float)i * 0.8f); /* 0..1 breathing */

        lv_draw_line_dsc_t ld;
        lv_draw_line_dsc_init(&ld);
        ld.color = BR_THEME_ACCENT;
        ld.width = 2;
        ld.opa = (lv_opa_t)(35 + b * 55);
        ld.p1.x = cx;
        ld.p1.y = cy;
        ld.p2.x = nx;
        ld.p2.y = ny;
        ld.round_start = 1;
        ld.round_end = 1;
        lv_draw_line(&layer, &ld);

        int nr = MESH_NODE_R + (int)(b * 3.0f);
        lv_draw_rect_dsc_t rd;
        lv_draw_rect_dsc_init(&rd);
        rd.bg_color = BR_THEME_ACCENT;
        rd.bg_opa = (lv_opa_t)(150 + b * 105);
        rd.radius = LV_RADIUS_CIRCLE;
        lv_area_t a = {nx - nr, ny - nr, nx + nr, ny + nr};
        lv_draw_rect(&layer, &rd, &a);
    }

    lv_canvas_finish_layer(s_canvas, &layer);
}

static void update_clock(bool force)
{
    struct tm tmv;
    if (br_m5tab5_clock_now(&tmv)) {
        if (!force && tmv.tm_min == s_last_min) {
            return;
        }
        s_last_min = tmv.tm_min;
        char tbuf[8];
        snprintf(tbuf, sizeof(tbuf), "%02d:%02d", tmv.tm_hour, tmv.tm_min);
        lv_label_set_text(s_clock_label, tbuf);
        char dbuf[24];
        strftime(dbuf, sizeof(dbuf), "%a  %b %d", &tmv);
        lv_label_set_text(s_date_label, dbuf);
    } else {
        if (!force && s_last_min == -2) {
            return;
        }
        s_last_min = -2; /* sentinel: showing the "unset" placeholder */
        lv_label_set_text(s_clock_label, "--:--");
        lv_label_set_text(s_date_label, "");
    }
}

static void mesh_timer_cb(lv_timer_t *t)
{
    (void)t;
    s_phase++;
    mesh_draw();
    update_clock(false);
}

void br_m5tab5_home_set_active(bool active)
{
    s_active = active;
    if (!s_timer) {
        return;
    }
    if (active) {
        update_clock(true);
        mesh_draw();
        lv_timer_resume(s_timer);
    } else {
        lv_timer_pause(s_timer);
    }
}

void br_m5tab5_home_set_device_count(int count)
{
    if (count < 0) {
        count = 0;
    }
    if (count > MESH_MAX_NODES) {
        count = MESH_MAX_NODES;
    }
    s_node_count = count;
    if (s_active) {
        mesh_draw();
    }
}

void br_m5tab5_home_set_health(br_health_t level, const char *text)
{
    if (s_health_label && text) {
        lv_label_set_text(s_health_label, text);
        lv_obj_set_style_text_color(s_health_label, br_m5tab5_health_color(level), LV_STATE_DEFAULT);
    }
}

lv_obj_t *br_m5tab5_home_build_ambient(lv_obj_t *parent)
{
    s_root = lv_obj_create(parent);
    ESP_RETURN_ON_FALSE(s_root, NULL, BR_M5TAB5_TAG, "Failed to create the ambient root");
    lv_obj_remove_style_all(s_root);
    lv_obj_set_size(s_root, LV_PCT(100), LV_PCT(100));
    br_m5tab5_theme_apply_page(s_root, true);
    lv_obj_center(s_root);
    lv_obj_clear_flag(s_root, LV_OBJ_FLAG_SCROLLABLE);
    add_touch_event_handler(s_root);

    /* Live mesh canvas (fixed square in PSRAM, centered). Fail-soft: no PSRAM -> clock only. */
    s_canvas_buf = heap_caps_malloc(MESH_CANVAS_SZ * MESH_CANVAS_SZ * 2, MALLOC_CAP_SPIRAM);
    if (s_canvas_buf) {
        s_canvas = lv_canvas_create(s_root);
        if (s_canvas) {
            lv_canvas_set_buffer(s_canvas, s_canvas_buf, MESH_CANVAS_SZ, MESH_CANVAS_SZ, LV_COLOR_FORMAT_RGB565);
            lv_obj_align(s_canvas, LV_ALIGN_CENTER, 0, 0);
            lv_canvas_fill_bg(s_canvas, BR_THEME_BG, LV_OPA_COVER);
            add_touch_event_handler(s_canvas);
        }
    } else {
        ESP_LOGW(BR_M5TAB5_TAG, "No PSRAM for the ambient mesh; showing clock only");
    }

    /* Clock + date + health, centered on top of the mesh. */
    lv_obj_t *col = lv_obj_create(s_root);
    ESP_RETURN_ON_FALSE(col, NULL, BR_M5TAB5_TAG, "Failed to create the ambient text column");
    lv_obj_remove_style_all(col);
    lv_obj_set_size(col, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_align(col, LV_ALIGN_CENTER, 0, 0);
    lv_obj_set_flex_flow(col, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(col, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(col, 6, LV_PART_MAIN);
    lv_obj_clear_flag(col, LV_OBJ_FLAG_SCROLLABLE);
    add_touch_event_handler(col);

    s_clock_label = lv_label_create(col);
    lv_label_set_text(s_clock_label, "--:--");
    lv_obj_set_style_text_color(s_clock_label, BR_THEME_TEXT, LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(s_clock_label, &lv_font_montserrat_48, LV_PART_MAIN);
    add_touch_event_handler(s_clock_label);

    s_date_label = lv_label_create(col);
    lv_label_set_text(s_date_label, "");
    lv_obj_set_style_text_color(s_date_label, BR_THEME_TEXT_DIM, LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(s_date_label, &lv_font_montserrat_24, LV_PART_MAIN);
    add_touch_event_handler(s_date_label);

    s_health_label = lv_label_create(col);
    lv_label_set_text(s_health_label, "Smart home ready");
    lv_obj_set_style_text_color(s_health_label, BR_THEME_GREEN, LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(s_health_label, &lv_font_montserrat_24, LV_PART_MAIN);
    add_touch_event_handler(s_health_label);

    /* Animation timer, paused until the ambient screen is shown. */
    s_timer = lv_timer_create(mesh_timer_cb, MESH_TICK_MS, NULL);
    if (s_timer) {
        lv_timer_pause(s_timer);
    }

    s_last_min = -1;
    update_clock(true);
    return s_root;
}
