/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: CC0-1.0
 *
 */

#include "br_m5tab5_status_page.h"
#include "br_m5tab5_common.h"
#include "br_m5tab5_layout.h"

#include "esp_check.h"
#include "esp_err.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_openthread.h"
#include "esp_openthread_lock.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "lvgl.h"
#include "bsp/esp-bsp.h"
#include "freertos/FreeRTOS.h"
#include "lwip/ip6_addr.h"

#include <openthread/instance.h>
#include <openthread/ip6.h>
#include <openthread/link.h>
#include <openthread/thread.h>

#include <stdio.h>
#include <string.h>

static lv_obj_t *s_status_page = NULL;
static lv_obj_t *s_status_label = NULL;
static esp_timer_handle_t s_status_periodic = NULL; /* auto-refresh while the page is open */
static esp_timer_handle_t s_status_oneshot = NULL;  /* immediate refresh on open / Refresh tap */

#define STATUS_REFRESH_PERIOD_US (3 * 1000 * 1000)

/* Build the status text. Runs OFF the LVGL task: take the OpenThread lock, copy fields out, release
 * it, then (separately) take the display lock to update the label. The two locks are never held at
 * the same time, so this cannot deadlock against an OpenThread callback that updates the UI. */
static void status_build_text(char *buf, size_t len)
{
    size_t off = 0;

    esp_openthread_lock_acquire(portMAX_DELAY);
    otInstance *inst = esp_openthread_get_instance();
    if (inst) {
        otDeviceRole role = otThreadGetDeviceRole(inst);
        const char *nn = otThreadGetNetworkName(inst);
        off += snprintf(buf + off, len - off, "Thread role:  %s\n", otThreadDeviceRoleToString(role));
        off += snprintf(buf + off, len - off, "Network:      %s\n", nn ? nn : "-");
        off += snprintf(buf + off, len - off, "Channel:      %u\n", otLinkGetChannel(inst));
        off += snprintf(buf + off, len - off, "PAN ID:       0x%04x\n", otLinkGetPanId(inst));
        off += snprintf(buf + off, len - off, "RLOC16:       0x%04x\n", otThreadGetRloc16(inst));

        off += snprintf(buf + off, len - off, "\nThread IPv6:\n");
        for (const otNetifAddress *a = otIp6GetUnicastAddresses(inst); a != NULL && off < len; a = a->mNext) {
            ip6_addr_t ip6 = {0};
            memcpy(ip6.addr, a->mAddress.mFields.m8, sizeof(ip6.addr));
            off += snprintf(buf + off, len - off, "  %s\n", ip6addr_ntoa(&ip6));
        }
    } else {
        off += snprintf(buf + off, len - off, "OpenThread not ready\n");
    }
    esp_openthread_lock_release();

    off += snprintf(buf + off, len - off, "\nWi-Fi backbone:\n");
    wifi_ap_record_t ap;
    if (esp_wifi_sta_get_ap_info(&ap) == ESP_OK) {
        off += snprintf(buf + off, len - off, "  SSID: %s\n", (char *)ap.ssid);
    }
    esp_netif_t *sta = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
    if (sta) {
        esp_netif_ip_info_t ip;
        if (esp_netif_get_ip_info(sta, &ip) == ESP_OK && ip.ip.addr != 0) {
            off += snprintf(buf + off, len - off, "  IP:   " IPSTR "\n", IP2STR(&ip.ip));
            off += snprintf(buf + off, len - off, "  Web:  http://" IPSTR, IP2STR(&ip.ip));
        }
    }
}

/* esp_timer callback context (not the LVGL task) -- safe to take OT lock then display lock. */
static void status_refresh_cb(void *arg)
{
    (void)arg;
    static char buf[1024];
    status_build_text(buf, sizeof(buf));
    bsp_display_lock(portMAX_DELAY);
    if (s_status_label) {
        lv_label_set_text(s_status_label, buf);
    }
    bsp_display_unlock();
}

static void status_stop_timers(void)
{
    if (s_status_periodic) {
        esp_timer_stop(s_status_periodic);
    }
    if (s_status_oneshot) {
        esp_timer_stop(s_status_oneshot);
    }
}

static void status_ensure_timers(void)
{
    if (!s_status_periodic) {
        const esp_timer_create_args_t a = {.callback = status_refresh_cb, .name = "br_status_p"};
        esp_timer_create(&a, &s_status_periodic);
    }
    if (!s_status_oneshot) {
        const esp_timer_create_args_t a = {.callback = status_refresh_cb, .name = "br_status_1"};
        esp_timer_create(&a, &s_status_oneshot);
    }
}

/* Refresh button: kick an immediate refresh OFF the LVGL task via the one-shot timer (so this click
 * handler -- which runs under the display lock -- never grabs the OpenThread lock itself). */
static void status_refresh_button_cb(lv_event_t *e)
{
    (void)e;
    if (s_status_oneshot) {
        esp_timer_stop(s_status_oneshot);
        esp_timer_start_once(s_status_oneshot, 1000 /* ~immediately */);
    }
}

static void status_back_cb(lv_event_t *e)
{
    (void)e;
    status_stop_timers();
    if (s_status_page) {
        br_m5tab5_delete_page(s_status_page);
        s_status_page = NULL;
        s_status_label = NULL;
    }
    br_m5tab5_show_main_page();
}

static void status_open_cb(lv_event_t *e)
{
    (void)e;
    esp_err_t ret = ESP_OK;
    lv_obj_t *title = NULL;
    lv_obj_t *refresh_btn = NULL;
    lv_obj_t *back_btn = NULL;

    bsp_display_lock(portMAX_DELAY);
    if (s_status_page) { /* already open */
        bsp_display_unlock();
        return;
    }

    s_status_page = br_m5tab5_create_blank_page(lv_screen_active());
    ESP_GOTO_ON_FALSE(s_status_page, ESP_FAIL, exit, BR_M5TAB5_TAG, "Failed to create status page");
    lv_obj_set_style_pad_all(s_status_page, 20, LV_PART_MAIN);

    title = br_m5tab5_create_label(s_status_page, "Network Status", &lv_font_montserrat_32, lv_color_make(255, 140, 0),
                                   LV_ALIGN_TOP_MID, 0, 10);
    ESP_GOTO_ON_FALSE(title, ESP_FAIL, exit, BR_M5TAB5_TAG, "Failed to create status title");

    s_status_label = br_m5tab5_create_label(s_status_page, "Loading...", &lv_font_montserrat_24, lv_color_black(),
                                            LV_ALIGN_TOP_LEFT, 10, 80);
    ESP_GOTO_ON_FALSE(s_status_label, ESP_FAIL, exit, BR_M5TAB5_TAG, "Failed to create status label");

    refresh_btn = br_m5tab5_create_button(220, 80, status_refresh_button_cb, LV_EVENT_CLICKED, "Refresh", NULL);
    ESP_GOTO_ON_FALSE(refresh_btn, ESP_FAIL, exit, BR_M5TAB5_TAG, "Failed to create refresh button");
    br_m5tab5_add_btn_to_page(s_status_page, refresh_btn, LV_ALIGN_BOTTOM_LEFT, 0, 0);

    back_btn = br_m5tab5_create_button(220, 80, status_back_cb, LV_EVENT_CLICKED, "Back", NULL);
    ESP_GOTO_ON_FALSE(back_btn, ESP_FAIL, exit, BR_M5TAB5_TAG, "Failed to create back button");
    br_m5tab5_add_btn_to_page(s_status_page, back_btn, LV_ALIGN_BOTTOM_RIGHT, 0, 0);

    br_m5tab5_display_page(s_status_page);
    bsp_display_unlock();

    /* Auto-refresh while open + an immediate first refresh, both off the LVGL task. */
    status_ensure_timers();
    if (s_status_periodic) {
        esp_timer_start_periodic(s_status_periodic, STATUS_REFRESH_PERIOD_US);
    }
    if (s_status_oneshot) {
        esp_timer_start_once(s_status_oneshot, 1000);
    }
    return;

exit:
    if (ret != ESP_OK) {
        BR_M5TAB5_DELETE_OBJ_IF_EXIST(s_status_page);
        s_status_label = NULL;
    }
    bsp_display_unlock();
}

lv_obj_t *br_m5tab5_status_button_create(void)
{
    return br_m5tab5_create_button(620, 90, status_open_cb, LV_EVENT_CLICKED, "Network Status", NULL);
}
