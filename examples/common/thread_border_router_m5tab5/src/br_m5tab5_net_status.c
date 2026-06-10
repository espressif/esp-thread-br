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
#include <openthread/border_routing.h>
#include <openthread/dataset.h>
#include <openthread/ip6.h>
#include <openthread/link.h>
#include <openthread/thread.h>
#include <openthread/thread_ftd.h>

#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"

/* Lower-case-free uppercase hex of `n` bytes into `dst`. */
static void hex_bytes(char *dst, size_t dstsz, const uint8_t *src, size_t n)
{
    size_t pos = 0;
    for (size_t i = 0; i < n && pos + 3 <= dstsz; i++) {
        pos += snprintf(dst + pos, dstsz - pos, "%02X", src[i]);
    }
}

static br_role_t neighbor_role(const otNeighborInfo *ni)
{
    if (!ni->mIsChild) {
        return BR_ROLE_ROUTER;
    }
    return ni->mRxOnWhenIdle ? BR_ROLE_CHILD_MED : BR_ROLE_CHILD_SED;
}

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

        /* Neighbor table = devices directly reachable from this BR (children + adjacent routers). */
        otNeighborInfo ni;
        otNeighborInfoIterator it = OT_NEIGHBOR_INFO_ITERATOR_INIT;
        while (s->neighbor_count < BR_MAX_NEIGHBORS && otThreadGetNextNeighborInfo(ot, &it, &ni) == OT_ERROR_NONE) {
            br_neighbor_t *nb = &s->neighbors[s->neighbor_count++];
            nb->rloc16 = ni.mRloc16;
            nb->role = neighbor_role(&ni);
            nb->rssi = ni.mAverageRssi;
            nb->lqi = ni.mLinkQualityIn;
            nb->age_s = ni.mAge;
            nb->rx_on = ni.mRxOnWhenIdle;
            hex_bytes(nb->ext_addr, sizeof(nb->ext_addr), ni.mExtAddress.m8, sizeof(ni.mExtAddress.m8));
            if (nb->role == BR_ROLE_ROUTER) {
                s->router_count++;
            }
        }
        s->device_count = s->neighbor_count;
    }
    esp_openthread_lock_release();

    s->uptime_s = (uint32_t)(esp_timer_get_time() / 1000000);

    wifi_ap_record_t ap;
    if (esp_wifi_sta_get_ap_info(&ap) == ESP_OK) {
        strncpy(s->wifi_ssid, (const char *)ap.ssid, sizeof(s->wifi_ssid) - 1);
        s->wifi_rssi = ap.rssi;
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

bool br_m5tab5_net_status_get_dataset(br_dataset_t *out)
{
    if (!out) {
        return false;
    }
    memset(out, 0, sizeof(*out));

    esp_openthread_lock_acquire(portMAX_DELAY);
    otInstance *ot = esp_openthread_get_instance();
    if (!ot) {
        esp_openthread_lock_release();
        return false;
    }
    const char *nn = otThreadGetNetworkName(ot);
    if (nn) {
        strncpy(out->network_name, nn, sizeof(out->network_name) - 1);
    }
    const otExtendedPanId *epid = otThreadGetExtendedPanId(ot);
    if (epid) {
        hex_bytes(out->ext_panid, sizeof(out->ext_panid), epid->m8, sizeof(epid->m8));
    }
    out->panid = otLinkGetPanId(ot);
    out->channel = otLinkGetChannel(ot);
    out->partition_id = otThreadGetPartitionId(ot);
    out->thread_version = otThreadGetVersion();

    const otMeshLocalPrefix *mlp = otThreadGetMeshLocalPrefix(ot);
    if (mlp) {
        snprintf(out->mesh_local_prefix, sizeof(out->mesh_local_prefix), "%02x%02x:%02x%02x:%02x%02x:%02x%02x::/64",
                 mlp->m8[0], mlp->m8[1], mlp->m8[2], mlp->m8[3], mlp->m8[4], mlp->m8[5], mlp->m8[6], mlp->m8[7]);
    }
    otIp6Prefix omr;
    if (otBorderRoutingGetOmrPrefix(ot, &omr) == OT_ERROR_NONE) {
        otIp6PrefixToString(&omr, out->omr_prefix, sizeof(out->omr_prefix));
    } else {
        strncpy(out->omr_prefix, "--", sizeof(out->omr_prefix) - 1);
    }
    otNetworkKey nk;
    otThreadGetNetworkKey(ot, &nk);
    hex_bytes(out->network_key, sizeof(out->network_key), nk.m8, sizeof(nk.m8));
    otPskc pskc;
    otThreadGetPskc(ot, &pskc);
    hex_bytes(out->pskc, sizeof(out->pskc), pskc.m8, sizeof(pskc.m8));
    esp_openthread_lock_release();

    out->valid = true;
    return true;
}

bool br_m5tab5_net_status_get_backbone(br_backbone_t *out)
{
    if (!out) {
        return false;
    }
    memset(out, 0, sizeof(*out));

    wifi_ap_record_t ap;
    if (esp_wifi_sta_get_ap_info(&ap) == ESP_OK) {
        strncpy(out->ssid, (const char *)ap.ssid, sizeof(out->ssid) - 1);
        out->rssi = ap.rssi;
    }
    uint8_t mac[6];
    if (esp_wifi_get_mac(WIFI_IF_STA, mac) == ESP_OK) {
        snprintf(out->mac, sizeof(out->mac), "%02X:%02X:%02X:%02X:%02X:%02X", mac[0], mac[1], mac[2], mac[3], mac[4],
                 mac[5]);
    }
    esp_netif_t *sta = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
    if (sta) {
        esp_netif_ip_info_t ip;
        if (esp_netif_get_ip_info(sta, &ip) == ESP_OK && ip.ip.addr != 0) {
            out->wifi_connected = true;
            snprintf(out->ipv4, sizeof(out->ipv4), IPSTR, IP2STR(&ip.ip));
            snprintf(out->gateway, sizeof(out->gateway), IPSTR, IP2STR(&ip.gw));
            snprintf(out->netmask, sizeof(out->netmask), IPSTR, IP2STR(&ip.netmask));
        }
    }

    esp_openthread_lock_acquire(portMAX_DELAY);
    otInstance *ot = esp_openthread_get_instance();
    if (ot) {
        const otIp6Address *mleid = otThreadGetMeshLocalEid(ot);
        if (mleid) {
            otIp6AddressToString(mleid, out->mesh_local_addr, sizeof(out->mesh_local_addr));
        }
        otIp6Prefix omr;
        if (otBorderRoutingGetOmrPrefix(ot, &omr) == OT_ERROR_NONE) {
            otIp6PrefixToString(&omr, out->omr_addr, sizeof(out->omr_addr));
        }
    }
    esp_openthread_lock_release();
    return true;
}
