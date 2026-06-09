/*
 * SPDX-FileCopyrightText: 2025 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: CC0-1.0
 *
 */

#pragma once

#include "lvgl.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Register the OpenThread commissioning-event handler once at startup (so the "Add a device" screen
 * can auto-close when pairing completes). */
void br_m5tab5_add_device_init(void);

/* Open the "Add a device" screen: a commissioning QR + human code. Shows a transient warning instead
 * if Wi-Fi/Thread/border-routing aren't ready. */
void br_m5tab5_add_device_show(void);

#ifdef __cplusplus
} /* extern "C" */
#endif
