/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: CC0-1.0
 *
 */

#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "br_m5tab5_theme.h" /* br_health_t */

#ifdef __cplusplus
extern "C" {
#endif

#define BR_MAX_NEIGHBORS 16

/* One entry of the OpenThread neighbor table (a device directly reachable from this BR). */
typedef struct {
    uint16_t rloc16;
    br_role_t role;    /* router / MED / SED, classified from the neighbor flags */
    int8_t rssi;       /* average RSSI (dBm)                                      */
    uint8_t lqi;       /* link quality in (0..3)                                  */
    uint32_t age_s;    /* seconds since last heard                                */
    bool rx_on;        /* rx-on-when-idle (false => sleepy)                       */
    char ext_addr[17]; /* EUI-64 / extended address, hex                          */
} br_neighbor_t;

/* A single snapshot of network state, gathered off the LVGL task. Screens read this instead of calling
 * OpenThread / Wi-Fi APIs themselves (which keeps all the lock handling in one place). */
typedef struct {
    br_health_t health;  /* derived: good / connecting / needs-attention */
    int device_count;    /* Thread devices directly connected to this BR (neighbor count) */
    bool wifi_connected; /* STA has an IP                                                  */
    char wifi_ssid[33];  /* connected SSID (empty if none)                                 */
    char ip_str[16];     /* STA IPv4 (empty if none)                                       */
    int wifi_rssi;       /* STA RSSI (dBm), 0 if unknown                                   */
    uint32_t uptime_s;   /* seconds since boot                                             */
    /* Technical fields (surfaced on the Topology / Devices / Advanced screens): */
    char role[16];         /* OpenThread role string                                        */
    char network_name[33]; /* Thread network name                                           */
    uint8_t channel;       /* 802.15.4 channel                                              */
    uint16_t panid;        /* PAN ID                                                         */
    uint16_t rloc16;       /* RLOC16                                                         */
    int router_count;      /* neighbors that are routers                                     */
    int neighbor_count;    /* valid entries in neighbors[]                                   */
    br_neighbor_t neighbors[BR_MAX_NEIGHBORS];
} br_net_snapshot_t;

/* The active operational dataset + partition info (gathered on demand for the Credentials screen, so
 * the sensitive key material isn't sitting in the periodic snapshot). */
typedef struct {
    char network_name[33];
    char ext_panid[20]; /* 16 hex chars                          */
    uint16_t panid;
    uint8_t channel;
    char mesh_local_prefix[44]; /* e.g. fd11:2200:0:0::/64               */
    char omr_prefix[48];        /* on-mesh routable prefix (or "—")      */
    char network_key[40];       /* 32 hex chars                          */
    char pskc[40];              /* 32 hex chars                          */
    uint32_t partition_id;
    uint16_t thread_version; /* numeric (e.g. 4 == Thread 1.3)        */
    bool valid;
} br_dataset_t;

/* Backbone (Wi-Fi + IPv6) details, gathered on demand for the Connectivity screen. */
typedef struct {
    bool wifi_connected;
    char ssid[33];
    int rssi;
    char ipv4[16];
    char gateway[16];
    char netmask[16];
    char mac[18];
    char mesh_local_addr[46]; /* this BR's mesh-local EID */
    char omr_addr[46];        /* this BR's OMR address (global-ish) */
} br_backbone_t;

typedef void (*br_net_observer_cb)(const br_net_snapshot_t *snap);

/* Start the periodic background gather (~3 s). Safe to call once OpenThread is up. */
void br_m5tab5_net_status_start(void);

/* Register the observer invoked (on the LVGL task, under the display lock) after each gather. One
 * observer; the layout fans it out to whichever screens are showing. */
void br_m5tab5_net_status_register(br_net_observer_cb cb);

/* Copy the most recent snapshot (for instant refresh when a screen becomes visible). */
void br_m5tab5_net_status_get(br_net_snapshot_t *out);

/* Gather the active operational dataset on demand (takes the OT lock). Returns false if unavailable.
 * Call from the LVGL/UI task when opening the Credentials screen. */
bool br_m5tab5_net_status_get_dataset(br_dataset_t *out);

/* Gather backbone (Wi-Fi + IPv6) details on demand. Returns false if unavailable. */
bool br_m5tab5_net_status_get_backbone(br_backbone_t *out);

#ifdef __cplusplus
} /* extern "C" */
#endif
