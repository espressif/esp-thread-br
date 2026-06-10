/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: CC0-1.0
 *
 * The multi-page screens reached from the Dashboard nav grid. Each opens a full-screen overlay with a
 * navbar back to the home; data comes from br_m5tab5_net_status (no direct OpenThread calls here).
 */

#pragma once

#ifdef __cplusplus
extern "C" {
#endif

/* Structured mesh tree: this BR/Leader and its directly-reachable neighbors. */
void br_m5tab5_topology_show(void);

/* Thread neighbor list; tap a row for the device detail. */
void br_m5tab5_devices_show(void);

/* Backbone connectivity: Wi-Fi link + IPv4/IPv6 routing. */
void br_m5tab5_network_show(void);

/* Active operational dataset (network name, PAN ID, channel, keys with reveal). */
void br_m5tab5_credentials_show(void);

/* Radio + mesh diagnostics. */
void br_m5tab5_diagnostics_show(void);

#ifdef __cplusplus
} /* extern "C" */
#endif
