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
#define BR_THEME_INFO lv_color_hex(0x5AA9F0)     /* informational blue (routers)     */
#define BR_THEME_BG2 lv_color_hex(0x161B22)      /* slightly raised inset background */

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

/* ---------------------------------------------------------------------------
 * Multi-page primitives (Dashboard / Topology / Devices / Network / etc.)
 * ------------------------------------------------------------------------- */

/* Mesh role for badges/colors. Derived from the OpenThread neighbor table by the data layer. */
typedef enum {
    BR_ROLE_LEADER = 0, /* this border router          */
    BR_ROLE_ROUTER,     /* adjacent router             */
    BR_ROLE_CHILD_MED,  /* minimal end device (rx-on)  */
    BR_ROLE_CHILD_SED,  /* sleepy end device           */
    BR_ROLE_OFFLINE,    /* unreachable                 */
} br_role_t;

/* Color token for a role (teal leader, blue router, green MED, amber SED, dim offline). */
lv_color_t br_m5tab5_role_color(br_role_t role);

/* A full-screen scrollable page with the dark base style + a top navbar (title + back). Returns the
 * page; *content_out (if non-NULL) is a vertically-scrolling, padded column to add cards/rows into. */
lv_obj_t *br_m5tab5_page(const char *title, lv_event_cb_t back_cb, lv_obj_t **content_out);

/* An uppercase, dim section header (e.g. "FIRMWARE"). */
lv_obj_t *br_m5tab5_section_label(lv_obj_t *parent, const char *text);

/* A key/value row (key dim-left, value mono-right) on a full-width line. Returns the value label so the
 * caller can update it live (lv_label_set_text). */
lv_obj_t *br_m5tab5_kv_row(lv_obj_t *parent, const char *key, const char *value);

/* A small role badge ("LDR"/"RTR"/"MED"/"SED"/"OFF") tinted by role. */
lv_obj_t *br_m5tab5_role_badge(lv_obj_t *parent, br_role_t role);

/* Three link-quality bars (lqi 0..3) tinted by quality; greyed when !online. */
lv_obj_t *br_m5tab5_signal_bars(lv_obj_t *parent, int lqi, bool online);

/* A stat tile (small dim label, large value, dim footnote). Returns the tile; *value_out / *foot_out
 * (if non-NULL) receive the value/footnote labels for live updates. */
lv_obj_t *br_m5tab5_stat_tile(lv_obj_t *parent, const char *label, lv_obj_t **value_out, lv_obj_t **foot_out);

/* A tappable navigation tile (big symbol glyph + label) for the Dashboard grid. `symbol` is an
 * LV_SYMBOL_* string (or any text). */
lv_obj_t *br_m5tab5_nav_tile(lv_obj_t *parent, const char *symbol, const char *label, lv_event_cb_t cb, void *ud);

#ifdef __cplusplus
} /* extern "C" */
#endif
