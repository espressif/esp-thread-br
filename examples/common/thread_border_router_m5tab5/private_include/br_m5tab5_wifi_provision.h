/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: CC0-1.0
 *
 */

#pragma once

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Show the on-device Wi-Fi provisioning screen.
 *
 * Presents an AP scan list; tapping a network opens an on-screen keyboard for the password and then
 * hands the credentials to the launch task via esp_ot_wifi_provision_submit(). Registers Wi-Fi/IP
 * event handlers (once) to show the main page on success and re-prompt on failure. Used by the
 * on-device setup path (CONFIG_OPENTHREAD_BR_ONDEVICE_SETUP).
 *
 * @param[in] auto_scan  true to scan immediately (no saved credentials); false to show a
 *                       "connecting to saved Wi-Fi" status without scanning (the launch task is
 *                       already attempting the saved network -- avoids a scan racing the connect).
 */
void br_m5tab5_wifi_provision_show(bool auto_scan);

#ifdef __cplusplus
} /* extern "C" */
#endif
