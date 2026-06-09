/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: CC0-1.0
 *
 * First-run onboarding (timezone + home name) and the reusable pickers behind it. Also owns the
 * "home name" preference, which the Glance title uses to show "<name>'s Home".
 */

#include "br_m5tab5_onboarding.h"
#include "br_m5tab5_clock.h"
#include "br_m5tab5_common.h"
#include "br_m5tab5_layout.h"
#include "br_m5tab5_theme.h"

#include "esp_log.h"
#include "lvgl.h"
#include "nvs.h"
#include "bsp/esp-bsp.h"

#include <string.h>

#define BR_UI_NVS_NS "ui_config"
#define BR_NAME_NVS_KEY "home_name"
#define BR_DONE_NVS_KEY "onboarded"
#define BR_NAME_MAX 24

/* ---------- preferences ---------- */
void br_m5tab5_home_name_get(char *out, size_t len)
{
    if (!out || !len) {
        return;
    }
    out[0] = '\0';
    nvs_handle_t h;
    if (nvs_open(BR_UI_NVS_NS, NVS_READONLY, &h) == ESP_OK) {
        size_t l = len;
        nvs_get_str(h, BR_NAME_NVS_KEY, out, &l); /* leaves "" if unset */
        nvs_close(h);
    }
}

static void home_name_set(const char *name)
{
    nvs_handle_t h;
    if (nvs_open(BR_UI_NVS_NS, NVS_READWRITE, &h) == ESP_OK) {
        nvs_set_str(h, BR_NAME_NVS_KEY, name ? name : "");
        nvs_commit(h);
        nvs_close(h);
    }
}

bool br_m5tab5_onboarding_done(void)
{
    uint8_t done = 0;
    nvs_handle_t h;
    if (nvs_open(BR_UI_NVS_NS, NVS_READONLY, &h) == ESP_OK) {
        nvs_get_u8(h, BR_DONE_NVS_KEY, &done);
        nvs_close(h);
    }
    return done != 0;
}

static void onboarding_complete(void)
{
    nvs_handle_t h;
    if (nvs_open(BR_UI_NVS_NS, NVS_READWRITE, &h) == ESP_OK) {
        nvs_set_u8(h, BR_DONE_NVS_KEY, 1);
        nvs_commit(h);
        nvs_close(h);
    }
}

/* ---------- timezone picker ---------- */
static lv_obj_t *s_tz_page = NULL;
static void (*s_tz_done)(void) = NULL;

static void tz_finish(void)
{
    if (s_tz_page) {
        br_m5tab5_delete_page(s_tz_page);
        s_tz_page = NULL;
    }
    void (*done)(void) = s_tz_done;
    s_tz_done = NULL;
    if (done) {
        done();
    }
}

static void tz_back_cb(lv_event_t *e)
{
    (void)e;
    tz_finish();
}

static void tz_pick_cb(lv_event_t *e)
{
    const char *tz = (const char *)lv_event_get_user_data(e);
    if (tz) {
        br_m5tab5_clock_set_tz(tz);
    }
    tz_finish();
}

void br_m5tab5_tz_picker_show(void (*on_done)(void))
{
    s_tz_done = on_done;

    bsp_display_lock(portMAX_DELAY);
    s_tz_page = br_m5tab5_create_blank_page(lv_screen_active());
    if (!s_tz_page) {
        bsp_display_unlock();
        if (on_done) {
            on_done();
        }
        return;
    }
    br_m5tab5_theme_apply_page(s_tz_page, false);
    br_m5tab5_navbar(s_tz_page, "Time zone", tz_back_cb);

    lv_obj_t *card = br_m5tab5_card(s_tz_page, 90);
    if (card) {
        lv_obj_align(card, LV_ALIGN_CENTER, 0, 50);
        lv_obj_set_height(card, LV_PCT(80)); /* fixed height so the list scrolls if it overflows */
        lv_obj_set_flex_align(card, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_add_flag(card, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_scroll_dir(card, LV_DIR_VER);

        char cur[48];
        br_m5tab5_clock_get_tz(cur, sizeof(cur));
        size_t count = 0;
        const br_tz_choice_t *choices = br_m5tab5_clock_tz_choices(&count);
        for (size_t i = 0; i < count; i++) {
            bool active = (strcmp(cur, choices[i].tz) == 0);
            char lbl[48];
            snprintf(lbl, sizeof(lbl), "%s%s", active ? LV_SYMBOL_OK "  " : "", choices[i].label);
            br_m5tab5_theme_button(card, lbl, active ? BR_BTN_PRIMARY : BR_BTN_SECONDARY, tz_pick_cb,
                                   (void *)choices[i].tz);
        }
    }
    br_m5tab5_display_page(s_tz_page);
    bsp_display_unlock();
}

/* ---------- home-name editor ---------- */
static lv_obj_t *s_name_page = NULL;
static lv_obj_t *s_name_ta = NULL;
static void (*s_name_done)(void) = NULL;

static void name_finish(bool save)
{
    if (save && s_name_ta) {
        const char *txt = lv_textarea_get_text(s_name_ta);
        home_name_set(txt ? txt : "");
    }
    if (s_name_page) {
        br_m5tab5_delete_page(s_name_page);
        s_name_page = NULL;
    }
    s_name_ta = NULL;

    br_m5tab5_home_refresh_title(); /* reflect the new (or unchanged) name on the Glance card */

    void (*done)(void) = s_name_done;
    s_name_done = NULL;
    if (done) {
        done();
    }
}

static void name_kb_cb(lv_event_t *e)
{
    /* The keyboard's accept key is a convenience save; Skip is an explicit on-screen button (the
     * default keyboard has no reliable cancel key). */
    if (lv_event_get_code(e) == LV_EVENT_READY) {
        name_finish(true);
    }
}

static void name_save_cb(lv_event_t *e)
{
    (void)e;
    name_finish(true);
}

static void name_skip_cb(lv_event_t *e)
{
    (void)e;
    name_finish(false);
}

void br_m5tab5_name_editor_show(void (*on_done)(void))
{
    s_name_done = on_done;

    bsp_display_lock(portMAX_DELAY);
    s_name_page = br_m5tab5_create_blank_page(lv_screen_active());
    if (!s_name_page) {
        bsp_display_unlock();
        if (on_done) {
            on_done();
        }
        return;
    }
    br_m5tab5_theme_apply_page(s_name_page, false);

    lv_obj_t *title = br_m5tab5_create_label(s_name_page, "Name your home", &lv_font_montserrat_32, BR_THEME_TEXT,
                                             LV_ALIGN_TOP_MID, 0, 20);
    lv_obj_set_style_text_align(title, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);

    lv_obj_t *hint = br_m5tab5_create_label(s_name_page,
                                            "Personalises the home screen, e.g. \"Yanquan's Home\".\n"
                                            "Type a name and tap Save, or tap Skip.",
                                            &lv_font_montserrat_24, BR_THEME_TEXT_DIM, LV_ALIGN_TOP_MID, 0, 70);
    lv_obj_set_width(hint, LV_PCT(92));
    lv_obj_set_style_text_align(hint, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);

    s_name_ta = lv_textarea_create(s_name_page);
    lv_textarea_set_one_line(s_name_ta, true);
    lv_textarea_set_max_length(s_name_ta, BR_NAME_MAX);
    lv_textarea_set_placeholder_text(s_name_ta, "Your name");
    lv_obj_set_width(s_name_ta, LV_PCT(90));
    lv_obj_align(s_name_ta, LV_ALIGN_TOP_MID, 0, 145);
    lv_obj_set_style_text_font(s_name_ta, &lv_font_montserrat_28, LV_PART_MAIN);
    lv_obj_set_style_bg_color(s_name_ta, BR_THEME_RAISED, LV_PART_MAIN);
    lv_obj_set_style_text_color(s_name_ta, BR_THEME_TEXT, LV_PART_MAIN);
    lv_obj_set_style_border_color(s_name_ta, BR_THEME_ACCENT, LV_PART_MAIN);
    /* Seed with the current name so editing in Settings shows what's set. */
    char cur[BR_NAME_MAX + 1] = {0};
    br_m5tab5_home_name_get(cur, sizeof(cur));
    if (cur[0]) {
        lv_textarea_set_text(s_name_ta, cur);
    }

    /* Explicit Save / Skip buttons (clearer than relying on keyboard keys). */
    lv_obj_t *skip = br_m5tab5_create_button(200, 72, name_skip_cb, LV_EVENT_CLICKED, "Skip", NULL);
    br_m5tab5_add_btn_to_page(s_name_page, skip, LV_ALIGN_TOP_MID, -120, 220);
    lv_obj_t *save = br_m5tab5_create_button(200, 72, name_save_cb, LV_EVENT_CLICKED, "Save", NULL);
    br_m5tab5_add_btn_to_page(s_name_page, save, LV_ALIGN_TOP_MID, 120, 220);
    lv_obj_set_style_bg_color(save, BR_THEME_ACCENT, LV_STATE_DEFAULT);                    /* primary action */
    lv_obj_set_style_text_color(lv_obj_get_child(save, 0), BR_THEME_BG, LV_STATE_DEFAULT); /* dark on teal */

    lv_obj_t *kb = lv_keyboard_create(s_name_page);
    lv_obj_set_size(kb, LV_PCT(100), 380);
    lv_obj_align(kb, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_keyboard_set_textarea(kb, s_name_ta);
    lv_obj_set_style_bg_color(kb, BR_THEME_SURFACE, LV_PART_MAIN);
    lv_obj_set_style_bg_color(kb, BR_THEME_RAISED, LV_PART_ITEMS);
    lv_obj_set_style_text_color(kb, BR_THEME_TEXT, LV_PART_ITEMS);
    lv_obj_set_style_border_width(kb, 0, LV_PART_ITEMS);
    lv_obj_add_event_cb(kb, name_kb_cb, LV_EVENT_READY, NULL);

    br_m5tab5_display_page(s_name_page);
    bsp_display_unlock();
}

/* ---------- the first-run wizard ---------- */
static void onboarding_finish(void)
{
    onboarding_complete();
    br_m5tab5_show_main_page();
}

static void onboarding_step_name(void)
{
    br_m5tab5_name_editor_show(onboarding_finish);
}

void br_m5tab5_onboarding_run(void)
{
    ESP_LOGI(BR_M5TAB5_TAG, "Running first-run onboarding (timezone + home name)");
    br_m5tab5_tz_picker_show(onboarding_step_name);
}
