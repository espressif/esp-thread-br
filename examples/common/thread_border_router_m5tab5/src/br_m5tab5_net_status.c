/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: CC0-1.0
 *
 */

#include "br_m5tab5_net_status.h"
#include "br_m5tab5_common.h"

#include "esp_log.h"
#include "esp_netif.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "bsp/esp-bsp.h"

#include "esp_openthread.h"
#include "esp_openthread_lock.h"
#include <openthread/link.h>
#include <openthread/thread.h>

#include <string.h>
#include "freertos/FreeRTOS.h"

#define REFRESH_PERIOD_US (3 * 1000 * 1000)

static esp_timer_handle_t s_timer = NULL;
static br_net_observer_cb s_observer = NULL;
static portMUX_TYPE s_mux = portMUX_INITIALIZER_UNLOCKED;
static br_net_snapshot_t s_snapshot;

/* Runs on the esp_timer task. Takes ONLY the OpenThread lock (released before any other work) and the
 * Wi-Fi/netif calls (their own locks) — never the display lock, so there is no lock-order inversion
 * with UI callbacks that run under the display lock. */
static void gather(br_net_snapshot_t *s)
{
    memset(s, 0, sizeof(*s));
    bool attached = false;

    esp_openthread_lock_acquire(portMAX_DELAY);
    otInstance *ot = esp_openthread_get_instance();
    if (ot) {
        otDeviceRole role = otThreadGetDeviceRole(ot);
        const char *rs = otThreadDeviceRoleToString(role);
        if (rs) {
            strncpy(s->role, rs, sizeof(s->role) - 1);
        }
        const char *nn = otThreadGetNetworkName(ot);
        if (nn) {
            strncpy(s->network_name, nn, sizeof(s->network_name) - 1);
        }
        s->channel = otLinkGetChannel(ot);
        s->panid = otLinkGetPanId(ot);
        s->rloc16 = otThreadGetRloc16(ot);
        attached = (role == OT_DEVICE_ROLE_CHILD || role == OT_DEVICE_ROLE_ROUTER || role == OT_DEVICE_ROLE_LEADER);

        /* "Devices connected" = directly-attached neighbors (children + adjacent routers). */
        otNeighborInfo ni;
        otNeighborInfoIterator it = OT_NEIGHBOR_INFO_ITERATOR_INIT;
        int count = 0;
        while (otThreadGetNextNeighborInfo(ot, &it, &ni) == OT_ERROR_NONE) {
            count++;
        }
        s->device_count = count;
    }
    esp_openthread_lock_release();

    wifi_ap_record_t ap;
    if (esp_wifi_sta_get_ap_info(&ap) == ESP_OK) {
        strncpy(s->wifi_ssid, (const char *)ap.ssid, sizeof(s->wifi_ssid) - 1);
    }
    esp_netif_t *sta = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
    if (sta) {
        esp_netif_ip_info_t ip;
        if (esp_netif_get_ip_info(sta, &ip) == ESP_OK && ip.ip.addr != 0) {
            s->wifi_connected = true;
            snprintf(s->ip_str, sizeof(s->ip_str), IPSTR, IP2STR(&ip.ip));
        }
    }

    if (!s->wifi_connected) {
        s->health = BR_HEALTH_ERR; /* no Wi-Fi backbone */
    } else if (!attached) {
        s->health = BR_HEALTH_WARN; /* Wi-Fi up but Thread not formed/attached yet */
    } else {
        s->health = BR_HEALTH_GOOD;
    }
}

static void timer_cb(void *arg)
{
    (void)arg;
    br_net_snapshot_t s;
    gather(&s); /* takes + releases the OT lock; never holds it past here */

    portENTER_CRITICAL(&s_mux);
    s_snapshot = s;
    portEXIT_CRITICAL(&s_mux);

    /* Push to the UI under the display lock. The OT lock was already released in gather(), so the two
     * locks are never held together. (Same pattern as the original status page.) */
    if (s_observer) {
        bsp_display_lock(portMAX_DELAY);
        s_observer(&s);
        bsp_display_unlock();
    }
}

void br_m5tab5_net_status_start(void)
{
    if (s_timer) {
        return;
    }
    const esp_timer_create_args_t args = {.callback = timer_cb, .name = "br_netstat"};
    if (esp_timer_create(&args, &s_timer) != ESP_OK) {
        s_timer = NULL;
        ESP_LOGW(BR_M5TAB5_TAG, "Failed to create net-status timer");
        return;
    }
    esp_timer_start_periodic(s_timer, REFRESH_PERIOD_US);
}

void br_m5tab5_net_status_register(br_net_observer_cb cb)
{
    s_observer = cb;
}

void br_m5tab5_net_status_get(br_net_snapshot_t *out)
{
    if (!out) {
        return;
    }
    portENTER_CRITICAL(&s_mux);
    *out = s_snapshot;
    portEXIT_CRITICAL(&s_mux);
}
