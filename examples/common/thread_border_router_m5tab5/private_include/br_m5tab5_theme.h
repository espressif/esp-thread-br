/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: CC0-1.0
 *
 */

#pragma once

#include "lvgl.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ---------------------------------------------------------------------------
 * Consumer UI theme: dark, one calm teal accent. Green/amber/red are reserved
 * strictly for status (never used decoratively). All values are plain hex so a
 * caller writes `BR_THEME_ACCENT` wherever an lv_color_t is expected.
 * ------------------------------------------------------------------------- */
#define BR_THEME_BG lv_color_hex(0x0E1116)       /* base / ambient background        */
#define BR_THEME_SURFACE lv_color_hex(0x1A1F27)  /* cards                            */
#define BR_THEME_RAISED lv_color_hex(0x232A34)   /* pressed / inputs / secondary btn */
#define BR_THEME_TEXT lv_color_hex(0xF2F4F7)     /* primary text                     */
#define BR_THEME_TEXT_DIM lv_color_hex(0x9AA4B2) /* secondary text                   */
#define BR_THEME_ACCENT lv_color_hex(0x2DD4BF)   /* brand teal                       */
#define BR_THEME_GREEN lv_color_hex(0x34D399)    /* status: good                     */
#define BR_THEME_AMBER lv_color_hex(0xFBBF24)    /* status: warn                     */
#define BR_THEME_RED lv_color_hex(0xF87171)      /* status: error                    */

/* Health level — shared with the data layer (br_m5tab5_net_status) added in a later phase. */
typedef enum {
    BR_HEALTH_GOOD = 0,
    BR_HEALTH_WARN,
    BR_HEALTH_ERR,
} br_health_t;

/* Map a health level to its status color. */
lv_color_t br_m5tab5_health_color(br_health_t level);

/* Apply the dark base style to a full-screen page/container: bg, default text color, no border/radius,
 * no padding. Pass ambient=true for the resting screen (currently identical bg; reserved for tuning). */
void br_m5tab5_theme_apply_page(lv_obj_t *page, bool ambient);

/* A rounded surface "card": flex column, centered, padded, `width_pct` of the parent wide, height to
 * content. Rotation-safe (percentage width + flex). */
lv_obj_t *br_m5tab5_card(lv_obj_t *parent, lv_coord_t width_pct);

/* A small rounded status pill colored by `level` with dark text. */
lv_obj_t *br_m5tab5_status_pill(lv_obj_t *parent, br_health_t level, const char *text);

typedef enum {
    BR_BTN_PRIMARY,   /* accent fill, dark text       */
    BR_BTN_SECONDARY, /* raised-surface fill, light text */
    BR_BTN_DANGER,    /* red fill, dark text          */
} br_btn_style_t;

/* A themed, full-width (LV_PCT 100) button: rounded, padded, touch-handled. */
lv_obj_t *br_m5tab5_theme_button(lv_obj_t *parent, const char *txt, br_btn_style_t style, lv_event_cb_t cb,
                                 void *user_data);

/* A top navigation bar: a back chevron (left, invokes back_cb) + centered title. Rotation-safe. */
lv_obj_t *br_m5tab5_navbar(lv_obj_t *parent, const char *title, lv_event_cb_t back_cb);

#ifdef __cplusplus
} /* extern "C" */
#endif
