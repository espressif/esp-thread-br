/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: CC0-1.0
 *
 */

#include "br_m5tab5_wifi_provision.h"
#include "br_m5tab5_common.h"
#include "br_m5tab5_layout.h"
#include "br_m5tab5_theme.h"

#include "esp_check.h"
#include "esp_err.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_ot_wifi_cmd.h"
#include "esp_wifi.h"
#include "lvgl.h"
#include "bsp/esp-bsp.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define BR_PROV_MAX_AP 20

/* Pages: a persistent list page, plus password / connecting overlays created on demand. */
static lv_obj_t *s_list_page = NULL;
static lv_obj_t *s_list_obj = NULL;
static lv_obj_t *s_list_status = NULL; /* "Scanning..." / "Select a network" */
static lv_obj_t *s_pw_page = NULL;
static lv_obj_t *s_pw_ta = NULL;
static lv_obj_t *s_connecting_page = NULL;
static lv_obj_t *s_connecting_status = NULL;
static lv_obj_t *s_connecting_back = NULL;

static wifi_ap_record_t s_scan_results[BR_PROV_MAX_AP];
static uint16_t s_scan_count = 0;
static char s_selected_ssid[33] = {0};
static bool s_scanning = false;
static bool s_handlers_registered = false;

static const char *TAG = "br_prov";

/* ---------- forward declarations ---------- */
static void show_list_page(void);
static void start_scan(void);
static void show_password_page(const char *ssid, bool open);
static void do_connect(const char *ssid, const char *password);
static void show_connecting_page(const char *ssid);
static void ap_item_cb(lv_event_t *e);

/* ---------- cleanup ---------- */
static void provision_cleanup(void)
{
    /* Caller holds the display lock. Tear down every provisioning page. */
    BR_M5TAB5_DELETE_OBJ_IF_EXIST(s_pw_page);
    s_pw_ta = NULL;
    BR_M5TAB5_DELETE_OBJ_IF_EXIST(s_connecting_page);
    s_connecting_status = NULL;
    s_connecting_back = NULL;
    BR_M5TAB5_DELETE_OBJ_IF_EXIST(s_list_page);
    s_list_obj = NULL;
    s_list_status = NULL;
}

/* ---------- scan ---------- */
static void populate_list_async(void *arg)
{
    (void)arg;
    /* Runs in the LVGL task (via lv_async_call) -> display lock already held. */
    if (!s_list_obj) {
        return;
    }
    lv_obj_clean(s_list_obj);

    if (s_scan_count == 0) {
        if (s_list_status) {
            lv_label_set_text(s_list_status, "No networks found - tap Rescan");
        }
        s_scanning = false;
        return;
    }

    for (uint16_t i = 0; i < s_scan_count; i++) {
        const wifi_ap_record_t *ap = &s_scan_results[i];
        char text[64];
        bool open = (ap->authmode == WIFI_AUTH_OPEN);
        snprintf(text, sizeof(text), "%s   %ddBm%s", (char *)ap->ssid, ap->rssi, open ? "" : "  *");
        lv_obj_t *btn = lv_list_add_button(s_list_obj, LV_SYMBOL_WIFI, text);
        if (btn) {
            lv_obj_set_style_text_font(btn, &lv_font_montserrat_28, LV_PART_MAIN);
            lv_obj_set_style_pad_ver(btn, 18, LV_PART_MAIN); /* taller rows -> easier to tap */
            lv_obj_set_style_bg_color(btn, BR_THEME_SURFACE, LV_STATE_DEFAULT);
            lv_obj_set_style_bg_color(btn, BR_THEME_RAISED, LV_STATE_PRESSED);
            lv_obj_set_style_text_color(btn, BR_THEME_TEXT, LV_STATE_DEFAULT);
            lv_obj_add_event_cb(btn, ap_item_cb, LV_EVENT_CLICKED, (void *)(intptr_t)i);
        }
    }
    if (s_list_status) {
        lv_label_set_text(s_list_status, "Select a network");
    }
    s_scanning = false;
}

/* Collapse the raw scan into one entry per SSID. A network is often seen many times -- one beacon per
 * band (2.4/5 GHz) and per AP/mesh node, each a separate BSSID -- so the raw list is full of duplicates.
 * Wi-Fi pickers normally show each name once (the strongest); esp_ot_wifi_scan already sorts by signal,
 * so keeping the first occurrence of each SSID keeps the strongest. Hidden APs (blank SSID) are dropped.
 * Compacts s_scan_results in place; out <= i throughout, so the copy never overwrites unread entries. */
static void dedupe_scan_results(uint16_t count)
{
    uint16_t out = 0;
    for (uint16_t i = 0; i < count; i++) {
        const char *ssid = (const char *)s_scan_results[i].ssid;
        if (ssid[0] == '\0') {
            continue;
        }
        bool seen = false;
        for (uint16_t j = 0; j < out; j++) {
            if (strncmp((const char *)s_scan_results[j].ssid, ssid, sizeof(s_scan_results[j].ssid)) == 0) {
                seen = true;
                break;
            }
        }
        if (seen) {
            continue;
        }
        if (out != i) {
            s_scan_results[out] = s_scan_results[i];
        }
        out++;
    }
    s_scan_count = out;
}

static void scan_task(void *arg)
{
    (void)arg;
    uint16_t count = 0;
    esp_err_t err = esp_ot_wifi_scan(s_scan_results, BR_PROV_MAX_AP, &count);
    if (err == ESP_OK) {
        dedupe_scan_results(count);
    } else {
        s_scan_count = 0;
        ESP_LOGW(TAG, "scan failed: %s", esp_err_to_name(err));
    }
    lv_async_call(populate_list_async, NULL);
    vTaskDelete(NULL);
}

static void start_scan(void)
{
    if (s_scanning) {
        return;
    }
    s_scanning = true;
    if (s_list_status) {
        lv_label_set_text(s_list_status, "Scanning...");
    }
    if (s_list_obj) {
        lv_obj_clean(s_list_obj);
    }
    if (xTaskCreate(scan_task, "br_wifi_scan", 4096, NULL, 4, NULL) != pdPASS) {
        ESP_LOGE(TAG, "failed to start scan task");
        s_scanning = false;
        if (s_list_status) {
            lv_label_set_text(s_list_status, "Scan unavailable");
        }
    }
}

/* ---------- list page ---------- */
static void rescan_cb(lv_event_t *e)
{
    (void)e;
    start_scan();
}

static void ap_item_cb(lv_event_t *e)
{
    intptr_t idx = (intptr_t)lv_event_get_user_data(e);
    if (idx < 0 || idx >= s_scan_count) {
        return;
    }
    const wifi_ap_record_t *ap = &s_scan_results[idx];
    bool open = (ap->authmode == WIFI_AUTH_OPEN);
    strncpy(s_selected_ssid, (char *)ap->ssid, sizeof(s_selected_ssid) - 1);
    s_selected_ssid[sizeof(s_selected_ssid) - 1] = '\0';

    if (open) {
        do_connect(s_selected_ssid, "");
    } else {
        show_password_page(s_selected_ssid, open);
    }
}

static void show_list_page(void)
{
    esp_err_t ret = ESP_OK;
    lv_obj_t *title = NULL;
    lv_obj_t *rescan_btn = NULL;

    if (!s_list_page) {
        s_list_page = br_m5tab5_create_blank_page(lv_screen_active());
        ESP_GOTO_ON_FALSE(s_list_page, ESP_FAIL, exit, BR_M5TAB5_TAG, "Failed to create provisioning list page");
        lv_obj_set_style_pad_all(s_list_page, 16, LV_PART_MAIN);

        title = br_m5tab5_create_label(s_list_page, "Wi-Fi Setup", &lv_font_montserrat_32, BR_THEME_TEXT,
                                       LV_ALIGN_TOP_MID, 0, 6);
        ESP_GOTO_ON_FALSE(title, ESP_FAIL, exit, BR_M5TAB5_TAG, "Failed to create title");

        s_list_status = br_m5tab5_create_label(s_list_page, "Scanning...", &lv_font_montserrat_24, BR_THEME_TEXT_DIM,
                                               LV_ALIGN_TOP_MID, 0, 60);
        ESP_GOTO_ON_FALSE(s_list_status, ESP_FAIL, exit, BR_M5TAB5_TAG, "Failed to create status label");

        s_list_obj = lv_list_create(s_list_page);
        ESP_GOTO_ON_FALSE(s_list_obj, ESP_FAIL, exit, BR_M5TAB5_TAG, "Failed to create AP list");
        lv_obj_set_size(s_list_obj, LV_PCT(96), LV_PCT(72));
        lv_obj_align(s_list_obj, LV_ALIGN_TOP_MID, 0, 110);
        lv_obj_set_style_bg_color(s_list_obj, BR_THEME_SURFACE, LV_PART_MAIN);
        lv_obj_set_style_border_width(s_list_obj, 0, LV_PART_MAIN);
        lv_obj_set_style_radius(s_list_obj, 14, LV_PART_MAIN);
        lv_obj_set_style_text_color(s_list_obj, BR_THEME_TEXT, LV_PART_MAIN);

        rescan_btn = br_m5tab5_create_button(220, 80, rescan_cb, LV_EVENT_CLICKED, "Rescan", NULL);
        ESP_GOTO_ON_FALSE(rescan_btn, ESP_FAIL, exit, BR_M5TAB5_TAG, "Failed to create rescan button");
        br_m5tab5_add_btn_to_page(s_list_page, rescan_btn, LV_ALIGN_BOTTOM_MID, 0, 0);
    }

    br_m5tab5_display_page(s_list_page);

exit:
    if (ret != ESP_OK) {
        BR_M5TAB5_DELETE_OBJ_IF_EXIST(s_list_page);
        s_list_obj = NULL;
        s_list_status = NULL;
    }
}

/* ---------- password page ---------- */
static void pw_keyboard_cb(lv_event_t *e)
{
    lv_event_code_t code = lv_event_get_code(e);
    if (code == LV_EVENT_READY) {
        /* checkmark -> connect with the typed password */
        const char *pw = s_pw_ta ? lv_textarea_get_text(s_pw_ta) : "";
        do_connect(s_selected_ssid, pw ? pw : "");
    } else if (code == LV_EVENT_CANCEL) {
        /* X -> back to the network list */
        BR_M5TAB5_DELETE_OBJ_IF_EXIST(s_pw_page);
        s_pw_ta = NULL;
        show_list_page();
    }
}

static void show_password_page(const char *ssid, bool open)
{
    (void)open;
    esp_err_t ret = ESP_OK;
    lv_obj_t *title = NULL;
    lv_obj_t *kb = NULL;
    char title_text[80];

    if (s_list_page) {
        br_m5tab5_hidden_page(s_list_page);
    }

    s_pw_page = br_m5tab5_create_blank_page(lv_screen_active());
    ESP_GOTO_ON_FALSE(s_pw_page, ESP_FAIL, exit, BR_M5TAB5_TAG, "Failed to create password page");

    snprintf(title_text, sizeof(title_text), "Password for\n%s", ssid);
    title =
        br_m5tab5_create_label(s_pw_page, title_text, &lv_font_montserrat_28, BR_THEME_TEXT, LV_ALIGN_TOP_MID, 0, 30);
    ESP_GOTO_ON_FALSE(title, ESP_FAIL, exit, BR_M5TAB5_TAG, "Failed to create password title");
    lv_obj_set_style_text_align(title, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);

    s_pw_ta = lv_textarea_create(s_pw_page);
    ESP_GOTO_ON_FALSE(s_pw_ta, ESP_FAIL, exit, BR_M5TAB5_TAG, "Failed to create password textarea");
    lv_textarea_set_one_line(s_pw_ta, true);
    lv_textarea_set_password_mode(s_pw_ta, true);
    lv_textarea_set_placeholder_text(s_pw_ta, "Password");
    lv_obj_set_width(s_pw_ta, LV_PCT(90));
    lv_obj_align(s_pw_ta, LV_ALIGN_TOP_MID, 0, 150);
    lv_obj_set_style_text_font(s_pw_ta, &lv_font_montserrat_24, LV_PART_MAIN);
    lv_obj_set_style_bg_color(s_pw_ta, BR_THEME_RAISED, LV_PART_MAIN);
    lv_obj_set_style_text_color(s_pw_ta, BR_THEME_TEXT, LV_PART_MAIN);
    lv_obj_set_style_border_color(s_pw_ta, BR_THEME_ACCENT, LV_PART_MAIN);

    kb = lv_keyboard_create(s_pw_page);
    ESP_GOTO_ON_FALSE(kb, ESP_FAIL, exit, BR_M5TAB5_TAG, "Failed to create keyboard");
    /* The default keyboard is ~half the parent height (~640 px on this 1280-px-tall panel), which is
     * far too tall. Constrain it to a comfortable touch height anchored at the bottom of the screen. */
    lv_obj_set_size(kb, LV_PCT(100), 380);
    lv_obj_align(kb, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_obj_set_style_bg_color(kb, BR_THEME_SURFACE, LV_PART_MAIN);
    lv_obj_set_style_bg_color(kb, BR_THEME_RAISED, LV_PART_ITEMS);
    lv_obj_set_style_text_color(kb, BR_THEME_TEXT, LV_PART_ITEMS);
    lv_obj_set_style_border_width(kb, 0, LV_PART_ITEMS);
    lv_keyboard_set_textarea(kb, s_pw_ta);
    lv_obj_add_event_cb(kb, pw_keyboard_cb, LV_EVENT_READY, NULL);
    lv_obj_add_event_cb(kb, pw_keyboard_cb, LV_EVENT_CANCEL, NULL);

    br_m5tab5_display_page(s_pw_page);

exit:
    if (ret != ESP_OK) {
        BR_M5TAB5_DELETE_OBJ_IF_EXIST(s_pw_page);
        s_pw_ta = NULL;
        show_list_page();
    }
}

/* ---------- connecting page ---------- */
static void connecting_back_cb(lv_event_t *e)
{
    (void)e;
    BR_M5TAB5_DELETE_OBJ_IF_EXIST(s_connecting_page);
    s_connecting_status = NULL;
    s_connecting_back = NULL;
    show_list_page();
}

static void show_connecting_page(const char *ssid)
{
    esp_err_t ret = ESP_OK;
    lv_obj_t *title = NULL;
    lv_obj_t *spinner = NULL;
    char status_text[80];

    if (s_pw_page) {
        br_m5tab5_hidden_page(s_pw_page);
    }
    if (s_list_page) {
        br_m5tab5_hidden_page(s_list_page);
    }

    s_connecting_page = br_m5tab5_create_blank_page(lv_screen_active());
    ESP_GOTO_ON_FALSE(s_connecting_page, ESP_FAIL, exit, BR_M5TAB5_TAG, "Failed to create connecting page");

    title = br_m5tab5_create_label(s_connecting_page, "Connecting", &lv_font_montserrat_32, BR_THEME_TEXT,
                                   LV_ALIGN_TOP_MID, 0, 80);
    ESP_GOTO_ON_FALSE(title, ESP_FAIL, exit, BR_M5TAB5_TAG, "Failed to create connecting title");

    spinner = lv_spinner_create(s_connecting_page);
    ESP_GOTO_ON_FALSE(spinner, ESP_FAIL, exit, BR_M5TAB5_TAG, "Failed to create spinner");
    /* 200 deg arc (the LVGL default). A small angle (e.g. 60) makes the eased start-angle overtake the
     * end-angle, flipping the drawn clockwise span from ~0 to ~360 -> the arc "jumps" to nearly full. */
    lv_spinner_set_anim_params(spinner, 1000, 200);
    lv_obj_set_size(spinner, 120, 120);
    lv_obj_align(spinner, LV_ALIGN_CENTER, 0, -40);
    lv_obj_set_style_arc_color(spinner, BR_THEME_RAISED, LV_PART_MAIN);
    lv_obj_set_style_arc_color(spinner, BR_THEME_ACCENT, LV_PART_INDICATOR);
    lv_obj_set_style_arc_width(spinner, 12, LV_PART_INDICATOR);
    lv_obj_set_style_arc_width(spinner, 12, LV_PART_MAIN);

    snprintf(status_text, sizeof(status_text), "Connecting to %s...", ssid);
    s_connecting_status = br_m5tab5_create_label(s_connecting_page, status_text, &lv_font_montserrat_24,
                                                 BR_THEME_TEXT_DIM, LV_ALIGN_CENTER, 0, 80);
    ESP_GOTO_ON_FALSE(s_connecting_status, ESP_FAIL, exit, BR_M5TAB5_TAG, "Failed to create connecting status");

    /* "Back" appears only after a failure (see wifi_event_handler). */
    s_connecting_back = br_m5tab5_create_button(240, 80, connecting_back_cb, LV_EVENT_CLICKED, "Back", NULL);
    ESP_GOTO_ON_FALSE(s_connecting_back, ESP_FAIL, exit, BR_M5TAB5_TAG, "Failed to create back button");
    br_m5tab5_add_btn_to_page(s_connecting_page, s_connecting_back, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_obj_add_flag(s_connecting_back, LV_OBJ_FLAG_HIDDEN);

    br_m5tab5_display_page(s_connecting_page);

exit:
    if (ret != ESP_OK) {
        BR_M5TAB5_DELETE_OBJ_IF_EXIST(s_connecting_page);
        s_connecting_status = NULL;
        s_connecting_back = NULL;
        show_list_page();
    }
}

static void do_connect(const char *ssid, const char *password)
{
    /* Runs in the LVGL task (button/keyboard callback). Hand the credentials to the launch task,
     * which performs the actual connect, then show the connecting UI. */
    show_connecting_page(ssid);
    esp_err_t err = esp_ot_wifi_provision_submit(ssid, password);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "provision submit failed: %s", esp_err_to_name(err));
    }
}

/* ---------- Wi-Fi / IP events ---------- */
static void wifi_event_handler(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    (void)arg;
    if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        /* Connected: tear down provisioning, then run first-run onboarding (timezone + home name) the
         * very first time, or just show the home on subsequent connections. */
        bsp_display_lock(portMAX_DELAY);
        provision_cleanup();
        bsp_display_unlock();
        br_m5tab5_on_wifi_provisioned();
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        wifi_event_sta_disconnected_t *disc = (wifi_event_sta_disconnected_t *)data;
        uint8_t reason = disc ? disc->reason : WIFI_REASON_UNSPECIFIED;
        if (reason == WIFI_REASON_ASSOC_LEAVE) {
            /* Intentional disconnect while switching networks (Change Wi-Fi drops the old AP before
             * joining the new one) -- not a failure. Keep showing "Connecting" until the new
             * network's GOT_IP (or a real auth/not-found failure) arrives. */
            return;
        }
        const char *msg;
        switch (reason) {
        case WIFI_REASON_AUTH_FAIL:
        case WIFI_REASON_AUTH_EXPIRE:
        case WIFI_REASON_4WAY_HANDSHAKE_TIMEOUT:
        case WIFI_REASON_HANDSHAKE_TIMEOUT:
            msg = "Wrong password";
            break;
        case WIFI_REASON_NO_AP_FOUND:
            msg = "Network not found";
            break;
        default:
            msg = "Connection failed";
            break;
        }
        if (s_connecting_page && s_connecting_status) {
            /* A user-initiated attempt failed: show the reason and offer a way back to the list. The
             * launch loop keeps retrying the current credentials until it gives up, then waits for
             * the next submission (most recent credentials win). */
            bsp_display_lock(portMAX_DELAY);
            lv_label_set_text(s_connecting_status, msg);
            lv_obj_set_style_text_color(s_connecting_status, BR_THEME_RED, LV_STATE_DEFAULT);
            if (s_connecting_back) {
                lv_obj_remove_flag(s_connecting_back, LV_OBJ_FLAG_HIDDEN);
            }
            bsp_display_unlock();
        } else if (s_list_page && s_list_status && !s_scanning) {
            /* The saved-credentials attempt is failing while the list is shown -- prompt the user. */
            bsp_display_lock(portMAX_DELAY);
            lv_label_set_text(s_list_status, "Couldn't connect - pick a network or Rescan");
            lv_obj_set_style_text_color(s_list_status, BR_THEME_RED, LV_STATE_DEFAULT);
            bsp_display_unlock();
        }
    }
}

void br_m5tab5_wifi_provision_show(bool auto_scan)
{
    if (!s_handlers_registered) {
        esp_event_handler_instance_register(IP_EVENT, IP_EVENT_STA_GOT_IP, wifi_event_handler, NULL, NULL);
        esp_event_handler_instance_register(WIFI_EVENT, WIFI_EVENT_STA_DISCONNECTED, wifi_event_handler, NULL, NULL);
        s_handlers_registered = true;
    }
    show_list_page();
    if (auto_scan) {
        start_scan();
    } else if (s_list_status) {
        /* The launch task is connecting with saved credentials; don't scan concurrently. */
        lv_label_set_text(s_list_status, "Connecting to saved Wi-Fi...");
    }
}
