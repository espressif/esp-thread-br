/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: CC0-1.0
 *
 */

#pragma once

#include "lvgl.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Open the "Network details" (Advanced) screen — a read-only, dark-themed dump of the Thread +
 *        Wi-Fi state (role, network, channel, PAN ID, RLOC16, IPv6 addresses, Wi-Fi SSID/IP/web URL)
 *        with a nav-bar back button and periodic refresh. Reached from Settings.
 */
void br_m5tab5_advanced_show(void);

#ifdef __cplusplus
} /* extern "C" */
#endif
