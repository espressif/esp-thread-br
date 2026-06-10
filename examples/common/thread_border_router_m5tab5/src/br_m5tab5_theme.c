/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: CC0-1.0
 *
 */

#include "br_m5tab5_theme.h"
#include "br_m5tab5_common.h"
#include "br_m5tab5_screen_dimming.h"

#include "esp_check.h"

lv_color_t br_m5tab5_health_color(br_health_t level)
{
    switch (level) {
    case BR_HEALTH_GOOD:
        return BR_THEME_GREEN;
    case BR_HEALTH_WARN:
        return BR_THEME_AMBER;
    default:
        return BR_THEME_RED;
    }
}

void br_m5tab5_theme_apply_page(lv_obj_t *page, bool ambient)
{
    (void)ambient; /* ambient currently shares the base bg; kept for future tuning */
    lv_obj_set_style_bg_color(page, BR_THEME_BG, LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(page, LV_OPA_COVER, LV_STATE_DEFAULT);
    lv_obj_set_style_text_color(page, BR_THEME_TEXT, LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(page, 0, LV_PART_MAIN);
    lv_obj_set_style_radius(page, 0, LV_PART_MAIN);
}

lv_obj_t *br_m5tab5_card(lv_obj_t *parent, lv_coord_t width_pct)
{
    lv_obj_t *card = lv_obj_create(parent);
    ESP_RETURN_ON_FALSE(card, NULL, BR_M5TAB5_TAG, "Failed to create a card");
    lv_obj_set_width(card, LV_PCT(width_pct));
    lv_obj_set_style_max_width(card, 640, LV_PART_MAIN); /* stay a tidy centered panel in landscape */
    lv_obj_set_height(card, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_color(card, BR_THEME_SURFACE, LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(card, LV_OPA_COVER, LV_STATE_DEFAULT);
    lv_obj_set_style_border_width(card, 0, LV_PART_MAIN);
    lv_obj_set_style_radius(card, 18, LV_PART_MAIN);
    lv_obj_set_style_pad_all(card, 22, LV_PART_MAIN);
    lv_obj_set_style_pad_row(card, 16, LV_PART_MAIN);
    lv_obj_set_style_text_color(card, BR_THEME_TEXT, LV_STATE_DEFAULT);
    lv_obj_set_flex_flow(card, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(card, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_clear_flag(card, LV_OBJ_FLAG_SCROLLABLE);
    add_touch_event_handler(card);
    return card;
}

lv_obj_t *br_m5tab5_status_pill(lv_obj_t *parent, br_health_t level, const char *text)
{
    lv_obj_t *pill = lv_obj_create(parent);
    ESP_RETURN_ON_FALSE(pill, NULL, BR_M5TAB5_TAG, "Failed to create a status pill");
    lv_obj_set_size(pill, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_color(pill, br_m5tab5_health_color(level), LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(pill, LV_OPA_COVER, LV_STATE_DEFAULT);
    lv_obj_set_style_radius(pill, LV_RADIUS_CIRCLE, LV_PART_MAIN);
    lv_obj_set_style_border_width(pill, 0, LV_PART_MAIN);
    lv_obj_set_style_pad_hor(pill, 20, LV_PART_MAIN);
    lv_obj_set_style_pad_ver(pill, 8, LV_PART_MAIN);
    lv_obj_clear_flag(pill, LV_OBJ_FLAG_SCROLLABLE);
    add_touch_event_handler(pill);

    lv_obj_t *lbl = lv_label_create(pill);
    ESP_RETURN_ON_FALSE(lbl, NULL, BR_M5TAB5_TAG, "Failed to create a status pill label");
    lv_label_set_text(lbl, text);
    lv_obj_set_style_text_color(lbl, BR_THEME_BG, LV_STATE_DEFAULT); /* dark text on a bright pill */
    lv_obj_set_style_text_font(lbl, &lv_font_montserrat_20, LV_PART_MAIN);
    lv_obj_center(lbl);
    return pill;
}

lv_obj_t *br_m5tab5_theme_button(lv_obj_t *parent, const char *txt, br_btn_style_t style, lv_event_cb_t cb,
                                 void *user_data)
{
    lv_obj_t *btn = lv_button_create(parent);
    ESP_RETURN_ON_FALSE(btn, NULL, BR_M5TAB5_TAG, "Failed to create a themed button");

    lv_color_t bg, fg;
    switch (style) {
    case BR_BTN_PRIMARY:
        bg = BR_THEME_ACCENT;
        fg = BR_THEME_BG;
        break;
    case BR_BTN_DANGER:
        bg = BR_THEME_RED;
        fg = BR_THEME_BG;
        break;
    default:
        bg = BR_THEME_RAISED;
        fg = BR_THEME_TEXT;
        break;
    }
    lv_obj_set_width(btn, LV_PCT(100));
    lv_obj_set_height(btn, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_color(btn, bg, LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(btn, LV_OPA_COVER, LV_STATE_DEFAULT);
    lv_obj_set_style_radius(btn, 12, LV_PART_MAIN);
    lv_obj_set_style_border_width(btn, 0, LV_PART_MAIN);
    lv_obj_set_style_pad_ver(btn, 16, LV_PART_MAIN);
    if (cb) {
        lv_obj_add_event_cb(btn, cb, LV_EVENT_CLICKED, user_data);
    }

    lv_obj_t *lbl = lv_label_create(btn);
    lv_label_set_text(lbl, txt);
    lv_obj_set_style_text_color(lbl, fg, LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(lbl, &lv_font_montserrat_28, LV_PART_MAIN);
    lv_obj_center(lbl);

    add_touch_event_handler(btn);
    return btn;
}

lv_obj_t *br_m5tab5_navbar(lv_obj_t *parent, const char *title, lv_event_cb_t back_cb)
{
    lv_obj_t *bar = lv_obj_create(parent);
    ESP_RETURN_ON_FALSE(bar, NULL, BR_M5TAB5_TAG, "Failed to create a navbar");
    lv_obj_remove_style_all(bar);
    lv_obj_set_size(bar, LV_PCT(100), LV_SIZE_CONTENT);
    lv_obj_set_style_pad_all(bar, 10, LV_PART_MAIN);
    lv_obj_align(bar, LV_ALIGN_TOP_MID, 0, 0);
    lv_obj_clear_flag(bar, LV_OBJ_FLAG_SCROLLABLE);

    if (back_cb) {
        lv_obj_t *back = lv_button_create(bar);
        lv_obj_align(back, LV_ALIGN_LEFT_MID, 0, 0);
        /* A comfortable finger target -- the old content-sized chevron with 12 px padding was a tiny
         * ~40 px hit box that was hard to tap. Fix a generous size and enlarge the glyph. */
        lv_obj_set_size(back, 110, 84);
        lv_obj_set_style_bg_color(back, BR_THEME_RAISED, LV_STATE_DEFAULT);
        lv_obj_set_style_bg_color(back, BR_THEME_ACCENT, LV_STATE_PRESSED);
        lv_obj_set_style_radius(back, 12, LV_PART_MAIN);
        lv_obj_set_style_border_width(back, 0, LV_PART_MAIN);
        lv_obj_add_event_cb(back, back_cb, LV_EVENT_CLICKED, NULL);
        lv_obj_t *bl = lv_label_create(back);
        lv_label_set_text(bl, LV_SYMBOL_LEFT);
        lv_obj_set_style_text_color(bl, BR_THEME_TEXT, LV_STATE_DEFAULT);
        lv_obj_set_style_text_font(bl, &lv_font_montserrat_28, LV_PART_MAIN);
        lv_obj_center(bl);
        add_touch_event_handler(back);
    }

    lv_obj_t *t = lv_label_create(bar);
    lv_label_set_text(t, title);
    lv_obj_set_style_text_color(t, BR_THEME_TEXT, LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(t, &lv_font_montserrat_28, LV_PART_MAIN);
    lv_obj_align(t, LV_ALIGN_CENTER, 0, 0);
    add_touch_event_handler(t);
    return bar;
}

/* ───────────────────────── multi-page primitives ───────────────────────── */

lv_color_t br_m5tab5_role_color(br_role_t role)
{
    switch (role) {
    case BR_ROLE_LEADER:
        return BR_THEME_ACCENT;
    case BR_ROLE_ROUTER:
        return BR_THEME_INFO;
    case BR_ROLE_CHILD_MED:
        return BR_THEME_GREEN;
    case BR_ROLE_CHILD_SED:
        return BR_THEME_AMBER;
    default:
        return BR_THEME_TEXT_DIM;
    }
}

lv_obj_t *br_m5tab5_page(const char *title, lv_event_cb_t back_cb, lv_obj_t **content_out)
{
    if (content_out) {
        *content_out = NULL;
    }
    lv_obj_t *page = br_m5tab5_create_blank_page(lv_screen_active());
    ESP_RETURN_ON_FALSE(page, NULL, BR_M5TAB5_TAG, "Failed to create page");
    br_m5tab5_theme_apply_page(page, false);
    lv_obj_set_flex_flow(page, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(page, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_clear_flag(page, LV_OBJ_FLAG_SCROLLABLE);

    br_m5tab5_navbar(page, title, back_cb);

    lv_obj_t *content = lv_obj_create(page);
    lv_obj_remove_style_all(content);
    lv_obj_set_width(content, LV_PCT(100));
    lv_obj_set_flex_grow(content, 1); /* fill the height below the navbar */
    lv_obj_set_style_max_width(content, 700, LV_PART_MAIN);
    lv_obj_set_flex_flow(content, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(content, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_hor(content, 14, LV_PART_MAIN);
    lv_obj_set_style_pad_bottom(content, 18, LV_PART_MAIN);
    lv_obj_set_style_pad_row(content, 12, LV_PART_MAIN);
    lv_obj_set_scroll_dir(content, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(content, LV_SCROLLBAR_MODE_AUTO);
    add_touch_event_handler(content);

    if (content_out) {
        *content_out = content;
    }
    return page;
}

lv_obj_t *br_m5tab5_section_label(lv_obj_t *parent, const char *text)
{
    lv_obj_t *lbl = lv_label_create(parent);
    ESP_RETURN_ON_FALSE(lbl, NULL, BR_M5TAB5_TAG, "Failed to create section label");
    lv_label_set_text(lbl, text);
    lv_obj_set_style_text_color(lbl, BR_THEME_TEXT_DIM, LV_PART_MAIN);
    lv_obj_set_style_text_font(lbl, &lv_font_montserrat_20, LV_PART_MAIN);
    lv_obj_set_width(lbl, LV_PCT(96));
    lv_obj_set_style_text_align(lbl, LV_TEXT_ALIGN_LEFT, LV_PART_MAIN);
    lv_obj_set_style_pad_top(lbl, 6, LV_PART_MAIN);
    add_touch_event_handler(lbl);
    return lbl;
}

lv_obj_t *br_m5tab5_kv_row(lv_obj_t *parent, const char *key, const char *value)
{
    lv_obj_t *row = lv_obj_create(parent);
    ESP_RETURN_ON_FALSE(row, NULL, BR_M5TAB5_TAG, "Failed to create kv row");
    lv_obj_remove_style_all(row);
    lv_obj_set_width(row, LV_PCT(100));
    lv_obj_set_height(row, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_ver(row, 5, LV_PART_MAIN);
    lv_obj_set_style_pad_column(row, 12, LV_PART_MAIN);
    lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);
    add_touch_event_handler(row);

    lv_obj_t *k = lv_label_create(row);
    lv_label_set_text(k, key);
    lv_obj_set_style_text_color(k, BR_THEME_TEXT_DIM, LV_PART_MAIN);
    lv_obj_set_style_text_font(k, &lv_font_montserrat_20, LV_PART_MAIN);

    lv_obj_t *v = lv_label_create(row);
    lv_label_set_text(v, value);
    lv_obj_set_style_text_color(v, BR_THEME_TEXT, LV_PART_MAIN);
    lv_obj_set_style_text_font(v, &lv_font_montserrat_20, LV_PART_MAIN);
    lv_obj_set_flex_grow(v, 1);
    lv_label_set_long_mode(v, LV_LABEL_LONG_DOT);
    lv_obj_set_style_text_align(v, LV_TEXT_ALIGN_RIGHT, LV_PART_MAIN);
    return v;
}

lv_obj_t *br_m5tab5_role_badge(lv_obj_t *parent, br_role_t role)
{
    static const char *const TXT[] = {"LDR", "RTR", "MED", "SED", "OFF"};
    const char *txt = TXT[(role <= BR_ROLE_OFFLINE) ? role : BR_ROLE_OFFLINE];
    lv_color_t col = br_m5tab5_role_color(role);

    lv_obj_t *b = lv_obj_create(parent);
    ESP_RETURN_ON_FALSE(b, NULL, BR_M5TAB5_TAG, "Failed to create role badge");
    lv_obj_remove_style_all(b);
    lv_obj_set_size(b, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_color(b, col, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(b, LV_OPA_20, LV_PART_MAIN);
    lv_obj_set_style_border_color(b, col, LV_PART_MAIN);
    lv_obj_set_style_border_width(b, 1, LV_PART_MAIN);
    lv_obj_set_style_border_opa(b, LV_OPA_50, LV_PART_MAIN);
    lv_obj_set_style_radius(b, 6, LV_PART_MAIN);
    lv_obj_set_style_pad_hor(b, 8, LV_PART_MAIN);
    lv_obj_set_style_pad_ver(b, 3, LV_PART_MAIN);
    lv_obj_clear_flag(b, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *l = lv_label_create(b);
    lv_label_set_text(l, txt);
    lv_obj_set_style_text_color(l, col, LV_PART_MAIN);
    lv_obj_set_style_text_font(l, &lv_font_montserrat_20, LV_PART_MAIN);
    lv_obj_center(l);
    return b;
}

lv_obj_t *br_m5tab5_signal_bars(lv_obj_t *parent, int lqi, bool online)
{
    lv_color_t col = !online ? BR_THEME_TEXT_DIM
        : lqi >= 3           ? BR_THEME_GREEN
        : lqi >= 2           ? BR_THEME_ACCENT
                             : BR_THEME_AMBER;
    lv_obj_t *box = lv_obj_create(parent);
    ESP_RETURN_ON_FALSE(box, NULL, BR_M5TAB5_TAG, "Failed to create signal bars");
    lv_obj_remove_style_all(box);
    lv_obj_set_size(box, 26, 24);
    lv_obj_set_flex_flow(box, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(box, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_END);
    lv_obj_set_style_pad_column(box, 2, LV_PART_MAIN);
    lv_obj_clear_flag(box, LV_OBJ_FLAG_SCROLLABLE);
    for (int n = 1; n <= 3; n++) {
        lv_obj_t *bar = lv_obj_create(box);
        lv_obj_remove_style_all(bar);
        lv_obj_set_size(bar, 5, 6 + n * 5);
        lv_obj_set_style_radius(bar, 1, LV_PART_MAIN);
        lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, LV_PART_MAIN);
        lv_obj_set_style_bg_color(bar, (n <= lqi) ? col : BR_THEME_RAISED, LV_PART_MAIN);
    }
    return box;
}

lv_obj_t *br_m5tab5_stat_tile(lv_obj_t *parent, const char *label, lv_obj_t **value_out, lv_obj_t **foot_out)
{
    lv_obj_t *tile = lv_obj_create(parent);
    ESP_RETURN_ON_FALSE(tile, NULL, BR_M5TAB5_TAG, "Failed to create stat tile");
    lv_obj_set_style_bg_color(tile, BR_THEME_SURFACE, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(tile, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_radius(tile, 14, LV_PART_MAIN);
    lv_obj_set_style_border_width(tile, 0, LV_PART_MAIN);
    lv_obj_set_style_pad_all(tile, 14, LV_PART_MAIN);
    lv_obj_set_style_pad_row(tile, 3, LV_PART_MAIN);
    lv_obj_set_height(tile, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(tile, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(tile, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    lv_obj_clear_flag(tile, LV_OBJ_FLAG_SCROLLABLE);
    add_touch_event_handler(tile);

    lv_obj_t *lab = lv_label_create(tile);
    lv_label_set_text(lab, label);
    lv_obj_set_style_text_color(lab, BR_THEME_TEXT_DIM, LV_PART_MAIN);
    lv_obj_set_style_text_font(lab, &lv_font_montserrat_20, LV_PART_MAIN);

    lv_obj_t *val = lv_label_create(tile);
    lv_label_set_text(val, "--");
    lv_obj_set_style_text_color(val, BR_THEME_TEXT, LV_PART_MAIN);
    lv_obj_set_style_text_font(val, &lv_font_montserrat_32, LV_PART_MAIN);

    lv_obj_t *foot = lv_label_create(tile);
    lv_label_set_text(foot, "");
    lv_obj_set_style_text_color(foot, BR_THEME_TEXT_DIM, LV_PART_MAIN);
    lv_obj_set_style_text_font(foot, &lv_font_montserrat_20, LV_PART_MAIN);

    if (value_out) {
        *value_out = val;
    }
    if (foot_out) {
        *foot_out = foot;
    }
    return tile;
}

lv_obj_t *br_m5tab5_nav_tile(lv_obj_t *parent, const char *symbol, const char *label, lv_event_cb_t cb, void *ud)
{
    lv_obj_t *tile = lv_obj_create(parent);
    ESP_RETURN_ON_FALSE(tile, NULL, BR_M5TAB5_TAG, "Failed to create nav tile");
    lv_obj_set_style_bg_color(tile, BR_THEME_SURFACE, LV_STATE_DEFAULT);
    lv_obj_set_style_bg_color(tile, BR_THEME_RAISED, LV_STATE_PRESSED);
    lv_obj_set_style_bg_opa(tile, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_radius(tile, 14, LV_PART_MAIN);
    lv_obj_set_style_border_width(tile, 0, LV_PART_MAIN);
    lv_obj_set_style_pad_all(tile, 12, LV_PART_MAIN);
    lv_obj_set_style_pad_row(tile, 6, LV_PART_MAIN);
    lv_obj_set_height(tile, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(tile, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(tile, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_clear_flag(tile, LV_OBJ_FLAG_SCROLLABLE);
    if (cb) {
        lv_obj_add_event_cb(tile, cb, LV_EVENT_CLICKED, ud);
    }
    add_touch_event_handler(tile);

    lv_obj_t *ic = lv_label_create(tile);
    lv_label_set_text(ic, symbol);
    lv_obj_set_style_text_color(ic, BR_THEME_ACCENT, LV_PART_MAIN);
    lv_obj_set_style_text_font(ic, &lv_font_montserrat_28, LV_PART_MAIN);

    lv_obj_t *lab = lv_label_create(tile);
    lv_label_set_text(lab, label);
    lv_obj_set_style_text_color(lab, BR_THEME_TEXT, LV_PART_MAIN);
    lv_obj_set_style_text_font(lab, &lv_font_montserrat_20, LV_PART_MAIN);
    return tile;
}
