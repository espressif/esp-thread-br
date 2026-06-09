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

/* A single snapshot of network state, gathered off the LVGL task. Screens read this instead of calling
 * OpenThread / Wi-Fi APIs themselves (which keeps all the lock handling in one place). */
typedef struct {
    br_health_t health;  /* derived: good / connecting / needs-attention */
    int device_count;    /* Thread devices directly connected to this BR (neighbor count) */
    bool wifi_connected; /* STA has an IP                                                  */
    char wifi_ssid[33];  /* connected SSID (empty if none)                                 */
    char ip_str[16];     /* STA IPv4 (empty if none)                                       */
    /* Technical fields (surfaced only on the Advanced screen): */
    char role[16];         /* OpenThread role string                                        */
    char network_name[33]; /* Thread network name                                           */
    uint8_t channel;       /* 802.15.4 channel                                              */
    uint16_t panid;        /* PAN ID                                                         */
    uint16_t rloc16;       /* RLOC16                                                         */
} br_net_snapshot_t;

typedef void (*br_net_observer_cb)(const br_net_snapshot_t *snap);

/* Start the periodic background gather (~3 s). Safe to call once OpenThread is up. */
void br_m5tab5_net_status_start(void);

/* Register the observer invoked (on the LVGL task, under the display lock) after each gather. One
 * observer; the layout fans it out to whichever screens are showing. */
void br_m5tab5_net_status_register(br_net_observer_cb cb);

/* Copy the most recent snapshot (for instant refresh when a screen becomes visible). */
void br_m5tab5_net_status_get(br_net_snapshot_t *out);

#ifdef __cplusplus
} /* extern "C" */
#endif
