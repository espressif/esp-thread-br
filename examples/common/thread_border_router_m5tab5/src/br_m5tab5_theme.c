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
