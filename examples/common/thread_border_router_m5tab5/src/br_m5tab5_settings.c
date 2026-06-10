/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: CC0-1.0
 *
 */

#include "br_m5tab5_settings.h"
#include "br_m5tab5_common.h"
#include "br_m5tab5_layout.h"
#include "br_m5tab5_onboarding.h" /* shared timezone picker + home-name editor */
#include "br_m5tab5_theme.h"

#if CONFIG_OPENTHREAD_BR_ONDEVICE_SETUP
#include "br_m5tab5_wifi_provision.h"
#endif

#include "esp_app_desc.h"
#include "esp_check.h"
#include "esp_err.h"
#include "esp_idf_version.h"
#include "esp_system.h"
#include "lvgl.h"
#include "bsp/esp-bsp.h"

#include <openthread/instance.h>

static lv_obj_t *s_settings_page = NULL;

static void settings_close(void)
{
    if (s_settings_page) {
        br_m5tab5_delete_page(s_settings_page);
        s_settings_page = NULL;
    }
}

static void settings_back_cb(lv_event_t *e)
{
    (void)e;
    settings_close();
    br_m5tab5_show_main_page();
}

#if CONFIG_OPENTHREAD_BR_ONDEVICE_SETUP
static void settings_change_wifi_cb(lv_event_t *e)
{
    (void)e;
    settings_close();
    br_m5tab5_wifi_provision_show(true);
}
#endif

/* Both pickers return here when done, reopening Settings. */
static void reopen_settings(void)
{
    br_m5tab5_settings_show();
}

static void settings_timezone_cb(lv_event_t *e)
{
    (void)e;
    settings_close();
    br_m5tab5_tz_picker_show(reopen_settings);
}

static void settings_homename_cb(lv_event_t *e)
{
    (void)e;
    settings_close();
    br_m5tab5_name_editor_show(reopen_settings);
}

static void settings_restart_cb(lv_event_t *e)
{
    (void)e;
    esp_restart();
}

void br_m5tab5_settings_show(void)
{
    bsp_display_lock(portMAX_DELAY);
    if (s_settings_page) {
        bsp_display_unlock();
        return;
    }

    lv_obj_t *content = NULL;
    s_settings_page = br_m5tab5_page("Settings", settings_back_cb, &content);
    if (!s_settings_page) {
        bsp_display_unlock();
        return;
    }

    lv_obj_t *card = br_m5tab5_card(content, 96);
    if (card) {
#if CONFIG_OPENTHREAD_BR_ONDEVICE_SETUP
        br_m5tab5_theme_button(card, "Change Wi-Fi", BR_BTN_SECONDARY, settings_change_wifi_cb, NULL);
#endif
        br_m5tab5_theme_button(card, "Home name", BR_BTN_SECONDARY, settings_homename_cb, NULL);
        br_m5tab5_theme_button(card, "Time zone", BR_BTN_SECONDARY, settings_timezone_cb, NULL);
        br_m5tab5_theme_button(card, "Restart", BR_BTN_SECONDARY, settings_restart_cb, NULL);
        br_m5tab5_theme_button(card, "Factory reset", BR_BTN_DANGER, br_m5tab5_factoryreset_confirm, NULL);
    }

    br_m5tab5_section_label(content, "Firmware");
    lv_obj_t *fw = br_m5tab5_card(content, 96);
    if (fw) {
        lv_obj_set_flex_align(fw, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
        const esp_app_desc_t *app = esp_app_get_description();
        br_m5tab5_kv_row(fw, "App", app ? app->version : "--");
        br_m5tab5_kv_row(fw, "OpenThread", otGetVersionString());
        br_m5tab5_kv_row(fw, "ESP-IDF", esp_get_idf_version());
    }

    br_m5tab5_section_label(content, "Device - M5Stack Tab5");
    lv_obj_t *dev = br_m5tab5_card(content, 96);
    if (dev) {
        lv_obj_set_flex_align(dev, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
        br_m5tab5_kv_row(dev, "SoC", "ESP32-P4 dual RISC-V");
        br_m5tab5_kv_row(dev, "Radio", "ESP32-C6 802.15.4 + Wi-Fi");
        br_m5tab5_kv_row(dev, "Memory", "32 MB PSRAM");
        br_m5tab5_kv_row(dev, "Display", "5\" 1280x720 touch");
    }

    br_m5tab5_display_page(s_settings_page);
    bsp_display_unlock();
}
