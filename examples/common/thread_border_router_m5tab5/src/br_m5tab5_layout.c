/*
 * SPDX-FileCopyrightText: 2025 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: CC0-1.0
 *
 */

#include "br_m5tab5_layout.h"
#include "br_m5tab5_common.h"
#include "br_m5tab5_epskc_page.h"
#include "br_m5tab5_home.h"
#include "br_m5tab5_net_status.h"
#include "br_m5tab5_onboarding.h"
#include "br_m5tab5_screen_dimming.h"
#include "br_m5tab5_settings.h"
#include "br_m5tab5_sound.h"
#include "br_m5tab5_status_page.h"
#include "br_m5tab5_theme.h"
#if CONFIG_OPENTHREAD_BR_ONDEVICE_SETUP
#include "br_m5tab5_wifi_provision.h"
#include "esp_ot_wifi_cmd.h"
#endif

#include "esp_check.h"
#include "esp_err.h"
#include "esp_netif.h"
#include "esp_timer.h"
#include "lvgl.h"
#include "bsp/esp-bsp.h"
#include "core/lv_obj_tree.h"

lv_obj_t *s_main_page = NULL;      /* home root: the "main page" for dimming + return-to-home */
static lv_obj_t *s_glance = NULL;  /* interactive home state                                  */
static lv_obj_t *s_ambient = NULL; /* resting home state (clock + live mesh)                   */

/* Glance card widgets, updated by the data-layer observer. */
static lv_obj_t *s_glance_title = NULL;
static lv_obj_t *s_glance_pill = NULL;
static lv_obj_t *s_glance_pill_label = NULL;
static lv_obj_t *s_glance_dev_label = NULL;
static lv_obj_t *s_glance_wifi_label = NULL;
static lv_obj_t *s_glance_url_label = NULL;

static void net_observer(const br_net_snapshot_t *s); /* defined below; used by home_wake */
static void apply_home_title(void);                   /* defined below; used by refresh_title */

lv_obj_t *br_m5tab5_get_main_page(void)
{
    return s_main_page;
}

/* Ambient <-> Glance toggles, driven by the inactivity controller (br_m5tab5_screen_dimming). Both
 * take the display lock — home_enter_ambient runs from the esp_timer task, home_wake from the LVGL
 * task (the esp_lvgl_port lock is recursive, so re-taking it there is safe). */
static void home_enter_ambient(void)
{
    bsp_display_lock(portMAX_DELAY);
    if (s_glance) {
        lv_obj_add_flag(s_glance, LV_OBJ_FLAG_HIDDEN);
    }
    if (s_ambient) {
        lv_obj_clear_flag(s_ambient, LV_OBJ_FLAG_HIDDEN);
    }
    br_m5tab5_home_set_active(true); /* start the live mesh + clock refresh */
    bsp_display_unlock();
}

static void home_wake(void)
{
    bsp_display_lock(portMAX_DELAY);
    br_m5tab5_home_set_active(false); /* stop the mesh while Glance is shown */
    if (s_ambient) {
        lv_obj_add_flag(s_ambient, LV_OBJ_FLAG_HIDDEN);
    }
    if (s_glance) {
        lv_obj_clear_flag(s_glance, LV_OBJ_FLAG_HIDDEN);
    }
    /* Refresh Glance from the last cached snapshot so it isn't stale on wake. Reads the cached copy
     * only (no OpenThread call here), so the display lock held above is never paired with the OT lock. */
    br_net_snapshot_t snap;
    br_m5tab5_net_status_get(&snap);
    net_observer(&snap);
    bsp_display_unlock();
}

static void home_screen_off(void)
{
    /* Backlight is off — pause the mesh so it doesn't render/draw current for an invisible screen. */
    bsp_display_lock(portMAX_DELAY);
    br_m5tab5_home_set_active(false);
    bsp_display_unlock();
}

void br_m5tab5_show_main_page(void)
{
    if (!s_main_page) {
        return;
    }
    home_wake(); /* returning to the home always lands on Glance (the interactive state) */
    br_m5tab5_display_page(s_main_page);
}

void br_m5tab5_home_refresh_title(void)
{
    bsp_display_lock(portMAX_DELAY);
    apply_home_title();
    bsp_display_unlock();
}

void br_m5tab5_on_wifi_provisioned(void)
{
    /* First successful Wi-Fi connection ever -> run onboarding (timezone + home name), which ends by
     * showing the home. Every later connection (e.g. Settings -> Change Wi-Fi) just shows the home. */
    if (!br_m5tab5_onboarding_done()) {
        br_m5tab5_onboarding_run();
    } else {
        br_m5tab5_show_main_page();
    }
}

static void glance_add_device_cb(lv_event_t *e)
{
    (void)e;
    br_m5tab5_add_device_show();
}

static void glance_settings_cb(lv_event_t *e)
{
    (void)e;
    br_m5tab5_settings_show();
}

/* Set the Glance title from the saved home name: "<name>'s Home", or "Smart Home" if unset. */
static void apply_home_title(void)
{
    if (!s_glance_title) {
        return;
    }
    char name[28] = {0};
    br_m5tab5_home_name_get(name, sizeof(name));
    if (name[0]) {
        char title[48];
        snprintf(title, sizeof(title), "%s's Home", name);
        lv_label_set_text(s_glance_title, title);
    } else {
        lv_label_set_text(s_glance_title, "Smart Home");
    }
}

/* Glance: the active home state — a live status card (health pill, device count, Wi-Fi, web URL)
 * plus the primary actions (Add a device, Settings). The card values are filled by net_observer. */
static lv_obj_t *home_build_glance(lv_obj_t *parent)
{
    lv_obj_t *g = lv_obj_create(parent);
    ESP_RETURN_ON_FALSE(g, NULL, BR_M5TAB5_TAG, "Failed to create the glance screen");
    lv_obj_remove_style_all(g);
    lv_obj_set_size(g, LV_PCT(100), LV_PCT(100));
    br_m5tab5_theme_apply_page(g, false);
    lv_obj_center(g);
    lv_obj_set_flex_flow(g, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(g, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_clear_flag(g, LV_OBJ_FLAG_SCROLLABLE);
    add_touch_event_handler(g);

    lv_obj_t *card = br_m5tab5_card(g, 92);
    ESP_RETURN_ON_FALSE(card, NULL, BR_M5TAB5_TAG, "Failed to create the glance card");

    s_glance_title = lv_label_create(card);
    lv_obj_set_style_text_color(s_glance_title, BR_THEME_TEXT, LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(s_glance_title, &lv_font_montserrat_32, LV_PART_MAIN);
    add_touch_event_handler(s_glance_title);
    apply_home_title(); /* "<name>'s Home" if the user set a name, else "Smart Home" */

    s_glance_pill = br_m5tab5_status_pill(card, BR_HEALTH_WARN, "Starting up");
    if (s_glance_pill) {
        s_glance_pill_label = lv_obj_get_child(s_glance_pill, 0);
    }

    s_glance_dev_label = lv_label_create(card);
    lv_label_set_text(s_glance_dev_label, "");
    lv_obj_set_style_text_color(s_glance_dev_label, BR_THEME_TEXT, LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(s_glance_dev_label, &lv_font_montserrat_28, LV_PART_MAIN);
    add_touch_event_handler(s_glance_dev_label);

    s_glance_wifi_label = lv_label_create(card);
    lv_label_set_text(s_glance_wifi_label, "");
    lv_obj_set_style_text_color(s_glance_wifi_label, BR_THEME_TEXT_DIM, LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(s_glance_wifi_label, &lv_font_montserrat_24, LV_PART_MAIN);
    add_touch_event_handler(s_glance_wifi_label);

    s_glance_url_label = lv_label_create(card);
    lv_label_set_text(s_glance_url_label, "");
    lv_obj_set_style_text_color(s_glance_url_label, BR_THEME_TEXT_DIM, LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(s_glance_url_label, &lv_font_montserrat_20, LV_PART_MAIN);
    lv_obj_add_flag(s_glance_url_label, LV_OBJ_FLAG_HIDDEN);
    add_touch_event_handler(s_glance_url_label);

    br_m5tab5_theme_button(card, "Add a device", BR_BTN_PRIMARY, glance_add_device_cb, NULL);
    br_m5tab5_theme_button(card, "Settings", BR_BTN_SECONDARY, glance_settings_cb, NULL);
    return g;
}

static const char *health_text(br_health_t h)
{
    switch (h) {
    case BR_HEALTH_GOOD:
        return "All good";
    case BR_HEALTH_WARN:
        return "Connecting...";
    default:
        return "Needs attention";
    }
}

/* The single data-layer observer (runs on the LVGL task, under the display lock). Updates both the
 * Glance card and the Ambient mesh/health line from one snapshot. */
static void net_observer(const br_net_snapshot_t *s)
{
    if (s_glance_pill && s_glance_pill_label) {
        lv_obj_set_style_bg_color(s_glance_pill, br_m5tab5_health_color(s->health), LV_STATE_DEFAULT);
        lv_label_set_text(s_glance_pill_label, health_text(s->health));
    }
    if (s_glance_dev_label) {
        char b[40];
        snprintf(b, sizeof(b), "%d device%s connected", s->device_count, s->device_count == 1 ? "" : "s");
        lv_label_set_text(s_glance_dev_label, b);
    }
    if (s_glance_wifi_label) {
        char b[56];
        if (s->wifi_connected) {
            snprintf(b, sizeof(b), "Wi-Fi: %s", s->wifi_ssid[0] ? s->wifi_ssid : "connected");
        } else {
            snprintf(b, sizeof(b), "Wi-Fi: not connected");
        }
        lv_label_set_text(s_glance_wifi_label, b);
    }
    if (s_glance_url_label) {
        if (s->wifi_connected && s->ip_str[0]) {
            char b[40];
            snprintf(b, sizeof(b), "Manage: http://%s", s->ip_str);
            lv_label_set_text(s_glance_url_label, b);
            lv_obj_clear_flag(s_glance_url_label, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(s_glance_url_label, LV_OBJ_FLAG_HIDDEN);
        }
    }

    br_m5tab5_home_set_device_count(s->device_count);
    br_m5tab5_home_set_health(s->health, health_text(s->health));

    /* Audio chimes on meaningful transitions. Suppressed for the first 5 s after boot to keep current
     * off the display/render boot inrush (weak battery); health-GOOD normally lands well after that. */
    static int s_chime_count = 0;
    static br_health_t s_chime_health = BR_HEALTH_ERR;
    if (esp_timer_get_time() > 5000000LL) {
        if (s->health == BR_HEALTH_GOOD && s_chime_health != BR_HEALTH_GOOD) {
            br_m5tab5_sound_play(BR_TONE_CONNECT); /* everything's up */
        } else if (s->health == BR_HEALTH_ERR && s_chime_health != BR_HEALTH_ERR) {
            br_m5tab5_sound_play(BR_TONE_ERROR);
        }
        if (s->device_count > s_chime_count) {
            br_m5tab5_sound_play(BR_TONE_DEVICE);
        }
    }
    s_chime_count = s->device_count;
    s_chime_health = s->health;
}

/* The Ambient (resting) home — live mesh + clock — is built by the br_m5tab5_home module. */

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
    lv_obj_set_style_bg_color(lv_screen_active(), BR_THEME_BG, LV_STATE_DEFAULT);
    br_m5tab5_create_base();
    bsp_display_unlock();
}

void br_m5tab5_create_ui(void)
{
    esp_err_t ret = ESP_OK;

    setup_inactivity_monitor();
    set_ambient_callbacks(home_enter_ambient, home_wake, home_screen_off);

    /* Home root: a dark full-screen page holding the Glance (active) and Ambient (resting) states. It
     * is the "main page" for the inactivity controller and the target of br_m5tab5_show_main_page(). */
    s_main_page = lv_obj_create(lv_screen_active());
    ESP_GOTO_ON_FALSE(s_main_page, ESP_FAIL, exit, BR_M5TAB5_TAG, "Failed to create the home page");
    lv_obj_remove_style_all(s_main_page);
    lv_obj_set_size(s_main_page, LV_PCT(100), LV_PCT(100));
    br_m5tab5_theme_apply_page(s_main_page, false);
    lv_obj_center(s_main_page);
    lv_obj_clear_flag(s_main_page, LV_OBJ_FLAG_SCROLLABLE);
    add_touch_event_handler(s_main_page);
    set_main_page_reference(s_main_page);

    s_glance = home_build_glance(s_main_page);
    ESP_GOTO_ON_FALSE(s_glance, ESP_FAIL, exit, BR_M5TAB5_TAG, "Failed to build the glance screen");
    s_ambient = br_m5tab5_home_build_ambient(s_main_page);
    ESP_GOTO_ON_FALSE(s_ambient, ESP_FAIL, exit, BR_M5TAB5_TAG, "Failed to build the ambient screen");
    lv_obj_add_flag(s_ambient, LV_OBJ_FLAG_HIDDEN); /* Glance is the default home state */

    br_m5tab5_add_device_init(); /* register the commissioning-event handler for the Add-device screen */

    /* Start the background data layer and fan its snapshots to the Glance card + Ambient mesh. */
    br_m5tab5_net_status_register(net_observer);
    br_m5tab5_net_status_start();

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
#else
    // No on-device provisioning UI: just show the main page.
    br_m5tab5_show_main_page();
#endif

exit:
    ESP_ERROR_CHECK(ret);
}
