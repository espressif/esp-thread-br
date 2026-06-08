/*
 * SPDX-FileCopyrightText: 2025 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: CC0-1.0
 *
 */

#include "br_m5tab5_layout.h"
#include "br_m5tab5_common.h"
#include "br_m5tab5_epskc_page.h"
#include "br_m5tab5_screen_dimming.h"
#include "br_m5tab5_status_page.h"
#if CONFIG_OPENTHREAD_BR_ONDEVICE_SETUP
#include "br_m5tab5_wifi_provision.h"
#include "esp_ot_wifi_cmd.h"
#endif
#if CONFIG_OPENTHREAD_BR_SOFTAP_SETUP
#include "esp_br_wifi_config.h"
#endif

#include "esp_check.h"
#include "esp_err.h"
#include "esp_netif.h"
#include "lvgl.h"
#include "bsp/esp-bsp.h"
#include "core/lv_obj_tree.h"
#if CONFIG_OPENTHREAD_BR_SOFTAP_SETUP
#include "esp_event.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lwip/ip_addr.h"
#endif

lv_obj_t *s_main_page = NULL;
static lv_obj_t *s_webgui_label = NULL;

lv_obj_t *br_m5tab5_get_main_page(void)
{
    return s_main_page;
}

/* The web-GUI URL label and the main-page show helper are always compiled (not gated on a
 * provisioning mode): the shared UI code (br_m5tab5_common.c) calls br_m5tab5_show_main_page()
 * unconditionally, and the label is useful whenever Wi-Fi is up. */
static void br_m5tab5_update_main_page_webgui(void)
{
    char webgui_url[64];

    if (!s_main_page) {
        return;
    }

    bsp_display_lock(portMAX_DELAY);

    esp_netif_t *sta_netif = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
    if (sta_netif) {
        esp_netif_ip_info_t ip_info;
        if (esp_netif_get_ip_info(sta_netif, &ip_info) == ESP_OK) {
            snprintf(webgui_url, sizeof(webgui_url), "Web GUI: http://" IPSTR, IP2STR(&ip_info.ip));

            if (!s_webgui_label) {
                s_webgui_label = br_m5tab5_create_label(s_main_page, webgui_url, &lv_font_montserrat_24,
                                                        lv_color_make(200, 100, 0), LV_ALIGN_BOTTOM_MID, 0, -120);
            } else {
                br_m5tab5_modify_label(s_webgui_label, webgui_url);
                lv_obj_set_style_text_color(s_webgui_label, lv_color_make(200, 100, 0), LV_STATE_DEFAULT);
            }
        }
    }

    bsp_display_unlock();
}

void br_m5tab5_show_main_page(void)
{
    if (s_main_page) {
        br_m5tab5_update_main_page_webgui();
        br_m5tab5_display_page(s_main_page);
    }
}

#if CONFIG_OPENTHREAD_BR_SOFTAP_SETUP
// Forward declaration
static void br_m5tab5_display_wifi_config_info(const char *ssid, const char *ip_addr);
static void br_m5tab5_display_wifi_connecting(void);
static void br_m5tab5_update_wifi_connecting_status(const char *status_text, lv_color_t color);
static void br_m5tab5_wifi_event_handler(void *arg, esp_event_base_t event_base, int32_t event_id, void *event_data);
#endif

void br_m5tab5_bsp_init(void)
{
    bsp_i2c_init();
    /* Display config for runtime rotation (IMU auto-rotate). esp_lvgl_port (>= 2.6, with
     * CONFIG_LVGL_PORT_ENABLE_PPA=y) offloads the 90/180/270 rotation to the ESP32-P4 PPA, so the
     * rotation runs in hardware -- fast even for a full frame. Config notes:
     *   - FULL-SCREEN buffer (H_RES * V_RES). A small PARTIAL buffer breaks in landscape: LVGL then
     *     renders the 1280-wide screen in ~26 narrow chunks and re-creates widget draw-layers for
     *     every chunk, overrunning LVGL's small builtin heap (LV_MEM, 64 kB) -> the LVGL task
     *     thrashes in lv_draw_layer_alloc_buf and trips the task watchdog. A full-screen buffer
     *     renders each frame in one pass, so the layer work happens once. (This is also the config
     *     the UI used before auto-rotation.) PPA keeps the full-frame rotation cheap.
     *   - SINGLE buffer (double_buffer = false): serializes render -> PPA-rotate -> flush so there is
     *     no race on the PPA's single output buffer.
     *   - PSRAM (ESP32-P4 GDMA and PPA can both access PSRAM): keeps the ~1.8 MB buffers out of the
     *     scarce internal RAM the three radios need.
     *   - full_refresh / direct_mode / avoid_tearing must stay OFF (they are: BSP_DISPLAY_LVGL_MODE
     *     depends on AVOID_TEAR = n); sw_rotate is incompatible with them. */
    bsp_display_cfg_t cfg = {
        .lvgl_port_cfg = ESP_LVGL_PORT_INIT_CONFIG(),
        .buffer_size = BSP_LCD_H_RES * BSP_LCD_V_RES,
        .double_buffer = false,
        .flags = {
            .buff_dma = true, .buff_spiram = true, .sw_rotate = true, /* runtime rotation for IMU auto-rotate */
        }};
    cfg.lvgl_port_cfg.task_stack = 12288;
    bsp_display_start_with_config(&cfg);
    /* Defaults to native portrait (720 W x 1280 H, rotation 0). br_m5tab5_autorotate_start() changes
     * the rotation at runtime from the BMI270 IMU; software rotation is enabled above so
     * lv_display_set_rotation() works, and the UI uses LV_PCT / centered layout so it reflows. */
}

void br_m5tab5_display_init(void)
{
    bsp_display_lock(0);
    bsp_display_brightness_set(20); /* 20% — keep panel current low (battery-friendly) */
    lv_obj_set_style_bg_color(lv_screen_active(), lv_color_make(237, 238, 239), LV_STATE_DEFAULT);
    br_m5tab5_create_base();
    bsp_display_unlock();
}

void br_m5tab5_create_ui(void)
{
    esp_err_t ret = ESP_OK;
    lv_obj_t *epskc_btn = NULL;
    lv_obj_t *factoryreset_btn = NULL;
    lv_obj_t *status_btn = NULL;

    setup_inactivity_monitor();

    br_m5tab5_add_esp_tiny_logo(lv_layer_top());

    s_main_page = br_m5tab5_create_blank_page(lv_screen_active());
    ESP_GOTO_ON_FALSE(s_main_page, ESP_FAIL, exit, BR_M5TAB5_TAG, "Failed to create the main page");

    set_main_page_reference(s_main_page);

    lv_obj_set_style_pad_all(s_main_page, 1, LV_PART_MAIN);
    lv_obj_set_style_pad_top(s_main_page, 0, LV_PART_MAIN);

    epskc_btn = br_m5tab5_epskc_ui_init(s_main_page);
    ESP_GOTO_ON_FALSE(epskc_btn, ESP_FAIL, exit, BR_M5TAB5_TAG,
                      "Failed to create the Ephemeral Key button for main page");
    br_m5tab5_add_btn_to_page(s_main_page, epskc_btn, LV_ALIGN_CENTER, 0, -70);

    factoryreset_btn = br_m5tab5_create_factoryreset_button(s_main_page);
    ESP_GOTO_ON_FALSE(factoryreset_btn, ESP_FAIL, exit, BR_M5TAB5_TAG,
                      "Failed to create the factoryreset button for main page");
    br_m5tab5_add_btn_to_page(s_main_page, factoryreset_btn, LV_ALIGN_BOTTOM_RIGHT, 0, 0);

    status_btn = br_m5tab5_status_button_create();
    ESP_GOTO_ON_FALSE(status_btn, ESP_FAIL, exit, BR_M5TAB5_TAG, "Failed to create the status button for main page");
    br_m5tab5_add_btn_to_page(s_main_page, status_btn, LV_ALIGN_CENTER, 0, 80);

#if CONFIG_OPENTHREAD_BR_ONDEVICE_SETUP
    {
        // On-device provisioning. If Wi-Fi is already connected (e.g. saved credentials connected
        // before the UI came up), show the main page. Otherwise show the provisioning screen: scan
        // immediately when there are no saved credentials, or show a "connecting to saved Wi-Fi"
        // status (no scan) while the launch task attempts the saved network.
        bool connected = false;
        esp_netif_t *sta = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
        if (sta) {
            esp_netif_ip_info_t ip;
            if (esp_netif_get_ip_info(sta, &ip) == ESP_OK && ip.ip.addr != 0) {
                connected = true;
            }
        }
        if (connected) {
            br_m5tab5_show_main_page();
        } else {
            char saved_ssid[33] = {0};
            bool has_creds = (esp_ot_wifi_config_get_ssid(saved_ssid) == ESP_OK);
            br_m5tab5_wifi_provision_show(!has_creds);
        }
    }
#elif CONFIG_OPENTHREAD_BR_SOFTAP_SETUP
    // Register a single handler for all Wi-Fi/IP events needed to track connection status
    esp_event_handler_instance_register(IP_EVENT, IP_EVENT_STA_GOT_IP, br_m5tab5_wifi_event_handler, NULL, NULL);
    esp_event_handler_instance_register(WIFI_EVENT, WIFI_EVENT_STA_START, br_m5tab5_wifi_event_handler, NULL, NULL);
    esp_event_handler_instance_register(WIFI_EVENT, WIFI_EVENT_STA_DISCONNECTED, br_m5tab5_wifi_event_handler, NULL,
                                        NULL);

    if (esp_br_wifi_config_is_active()) {
        // SoftAP is active, get info and display SoftAP page
        char ssid[32];
        char ip_addr[16];
        if (esp_br_wifi_config_get_softap_info(ssid, sizeof(ssid), ip_addr, sizeof(ip_addr)) == ESP_OK) {
            br_m5tab5_display_wifi_config_info(ssid, ip_addr);
        } else {
            // Fallback: hide main page if we can't get SoftAP info
            br_m5tab5_hidden_page(s_main_page);
        }
    } else {
        // Normal mode: show main page
        br_m5tab5_show_main_page();
    }
#else
    // No provisioning UI: just show the main page.
    br_m5tab5_show_main_page();
#endif

exit:
    ESP_ERROR_CHECK(ret);
}

#if CONFIG_OPENTHREAD_BR_SOFTAP_SETUP
static lv_obj_t *s_wifi_config_page = NULL;
static lv_obj_t *s_wifi_connecting_page = NULL;
static lv_obj_t *s_wifi_status_label = NULL;
static bool s_wifi_ever_connected = false; /* true once an IP is obtained */

static void br_m5tab5_wifi_event_handler(void *arg, esp_event_base_t event_base, int32_t event_id, void *event_data)
{
    (void)arg;

    if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_START) {
        // Transition from SoftAP config mode to a real connection attempt
        if (s_wifi_config_page && !esp_br_wifi_config_is_active()) {
            br_m5tab5_display_wifi_connecting();
            br_m5tab5_update_wifi_connecting_status("Connecting...", lv_color_make(80, 80, 80));
        }
    } else if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_DISCONNECTED) {
        wifi_event_sta_disconnected_t *disc = (wifi_event_sta_disconnected_t *)event_data;
        uint8_t reason = disc ? disc->reason : WIFI_REASON_UNSPECIFIED;

        bool on_connecting_page =
            s_wifi_connecting_page && !lv_obj_has_flag(s_wifi_connecting_page, LV_OBJ_FLAG_HIDDEN);
        if (!on_connecting_page) {
            // Wi-Fi dropped while on the main page — show connection page and spin
            // while the stack automatically retries; the next disconnect event will
            // show the appropriate error.
            br_m5tab5_display_wifi_connecting();
            br_m5tab5_update_wifi_connecting_status("Reconnecting...", lv_color_make(80, 80, 80));
        } else {
            // Already on connecting page — this disconnect ends a connection attempt.
            // Show the reason.
            const char *msg;
            if (s_wifi_ever_connected) {
                msg = "Wi-Fi disconnected";
            } else {
                switch (reason) {
                case WIFI_REASON_AUTH_FAIL:
                case WIFI_REASON_AUTH_EXPIRE:
                case WIFI_REASON_802_1X_AUTH_FAILED:
                    msg = "Wrong password";
                    break;
                case WIFI_REASON_NO_AP_FOUND:
                    msg = "Network not found";
                    break;
                default:
                    msg = "Connection failed";
                    break;
                }
            }
            br_m5tab5_update_wifi_connecting_status(msg, lv_color_make(200, 0, 0));
        }
    } else if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
        // Connection succeeded — record this and show main page
        s_wifi_ever_connected = true;
        bsp_display_lock(portMAX_DELAY);
        if (s_wifi_connecting_page) {
            br_m5tab5_hidden_page(s_wifi_connecting_page);
        }
        bsp_display_unlock();

        br_m5tab5_show_main_page();
    }
}

static void br_m5tab5_display_wifi_connecting(void)
{
    esp_err_t ret = ESP_OK;
    lv_obj_t *title_label = NULL;
    lv_obj_t *spinner = NULL;
    lv_obj_t *factoryreset_btn = NULL;

    bsp_display_lock(portMAX_DELAY);

    // Hide config page and main page
    if (s_wifi_config_page) {
        br_m5tab5_hidden_page(s_wifi_config_page);
    }
    if (s_main_page) {
        br_m5tab5_hidden_page(s_main_page);
    }

    if (!s_wifi_connecting_page) {
        s_wifi_connecting_page = br_m5tab5_create_blank_page(lv_screen_active());
        ESP_GOTO_ON_FALSE(s_wifi_connecting_page, ESP_FAIL, exit, BR_M5TAB5_TAG,
                          "Failed to create Wi-Fi connecting page");

        title_label = br_m5tab5_create_label(s_wifi_connecting_page, "Wi-Fi Connection", &lv_font_montserrat_32,
                                             lv_color_make(255, 140, 0), LV_ALIGN_TOP_MID, 0, 80);
        ESP_GOTO_ON_FALSE(title_label, ESP_FAIL, exit, BR_M5TAB5_TAG, "Failed to create title label");

        spinner = lv_spinner_create(s_wifi_connecting_page);
        lv_spinner_set_anim_params(spinner, 1000, 60);
        ESP_GOTO_ON_FALSE(spinner, ESP_FAIL, exit, BR_M5TAB5_TAG, "Failed to create spinner");
        lv_obj_set_size(spinner, 120, 120);
        lv_obj_align(spinner, LV_ALIGN_CENTER, 0, -40);
        lv_obj_set_style_arc_color(spinner, lv_color_make(255, 140, 0), LV_PART_INDICATOR);
        lv_obj_set_style_arc_width(spinner, 12, LV_PART_INDICATOR);
        lv_obj_set_style_arc_width(spinner, 12, LV_PART_MAIN);

        s_wifi_status_label = br_m5tab5_create_label(s_wifi_connecting_page, "Connecting...", &lv_font_montserrat_24,
                                                     lv_color_make(80, 80, 80), LV_ALIGN_CENTER, 0, 80);
        ESP_GOTO_ON_FALSE(s_wifi_status_label, ESP_FAIL, exit, BR_M5TAB5_TAG, "Failed to create status label");

        factoryreset_btn = br_m5tab5_create_factoryreset_button(s_wifi_connecting_page);
        ESP_GOTO_ON_FALSE(factoryreset_btn, ESP_FAIL, exit, BR_M5TAB5_TAG, "Failed to create factory reset button");
        br_m5tab5_add_btn_to_page(s_wifi_connecting_page, factoryreset_btn, LV_ALIGN_BOTTOM_RIGHT, 0, 0);
    }

    br_m5tab5_display_page(s_wifi_connecting_page);

exit:
    bsp_display_unlock();
    if (ret != ESP_OK) {
        BR_M5TAB5_DELETE_OBJ_IF_EXIST(s_wifi_connecting_page);
        s_wifi_status_label = NULL;
    }
}

static void br_m5tab5_update_wifi_connecting_status(const char *status_text, lv_color_t color)
{
    if (!s_wifi_status_label) {
        return;
    }
    bsp_display_lock(portMAX_DELAY);
    lv_label_set_text(s_wifi_status_label, status_text);
    lv_obj_set_style_text_color(s_wifi_status_label, color, LV_STATE_DEFAULT);
    bsp_display_unlock();
}

static void br_m5tab5_display_wifi_config_info(const char *ssid, const char *ip_addr)
{
    esp_err_t ret = ESP_OK;
    lv_obj_t *title_label = NULL;
    lv_obj_t *ssid_label = NULL;
    lv_obj_t *ip_label = NULL;
    lv_obj_t *hint_label = NULL;
    char ssid_text[64];
    char ip_text[64];

    bsp_display_lock(portMAX_DELAY);

    // If ssid is NULL or SoftAP is not active, switch to main page
    if (ssid == NULL || !esp_br_wifi_config_is_active()) {
        // Hide SoftAP page
        if (s_wifi_config_page) {
            br_m5tab5_hidden_page(s_wifi_config_page);
        }
        // Show main page and update webgui
        br_m5tab5_show_main_page();
        bsp_display_unlock();
        return;
    }

    // SoftAP is active, hide main page and show SoftAP config page
    if (s_main_page) {
        br_m5tab5_hidden_page(s_main_page);
    }

    // Create or update WiFi config page
    if (!s_wifi_config_page) {
        s_wifi_config_page = br_m5tab5_create_blank_page(lv_screen_active());
        ESP_GOTO_ON_FALSE(s_wifi_config_page, ESP_FAIL, exit, BR_M5TAB5_TAG, "Failed to create WiFi config page");
    }

    // Clear existing labels
    lv_obj_clean(s_wifi_config_page);

    // Create title
    title_label = br_m5tab5_create_label(s_wifi_config_page, "Wi-Fi Configuration", &lv_font_montserrat_32,
                                         lv_color_make(255, 140, 0), LV_ALIGN_TOP_MID, 0, 80);
    ESP_GOTO_ON_FALSE(title_label, ESP_FAIL, exit, BR_M5TAB5_TAG, "Failed to create title label");

    // Create SSID label
    snprintf(ssid_text, sizeof(ssid_text), "SSID: %s", ssid);
    ssid_label = br_m5tab5_create_label(s_wifi_config_page, ssid_text, &lv_font_montserrat_28, lv_color_black(),
                                        LV_ALIGN_CENTER, 0, -60);
    ESP_GOTO_ON_FALSE(ssid_label, ESP_FAIL, exit, BR_M5TAB5_TAG, "Failed to create SSID label");

    // Create IP label
    snprintf(ip_text, sizeof(ip_text), "IP: %s", ip_addr);
    ip_label = br_m5tab5_create_label(s_wifi_config_page, ip_text, &lv_font_montserrat_28, lv_color_black(),
                                      LV_ALIGN_CENTER, 0, 0);
    ESP_GOTO_ON_FALSE(ip_label, ESP_FAIL, exit, BR_M5TAB5_TAG, "Failed to create IP label");

    // Create hint label
    hint_label = br_m5tab5_create_label(s_wifi_config_page, "Connect and visit in browser", &lv_font_montserrat_20,
                                        lv_color_make(100, 100, 100), LV_ALIGN_CENTER, 0, 60);
    ESP_GOTO_ON_FALSE(hint_label, ESP_FAIL, exit, BR_M5TAB5_TAG, "Failed to create hint label");

    // Display the page
    br_m5tab5_display_page(s_wifi_config_page);

exit:
    bsp_display_unlock();
    if (ret != ESP_OK) {
        BR_M5TAB5_DELETE_OBJ_IF_EXIST(s_wifi_config_page);
    }
}
#endif
