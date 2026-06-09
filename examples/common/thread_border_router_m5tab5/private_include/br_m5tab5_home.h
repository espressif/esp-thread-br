/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: CC0-1.0
 *
 */

#pragma once

#include <stdbool.h>

#include "br_m5tab5_theme.h"
#include "lvgl.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Build the Ambient (resting) home screen: a gently "breathing" Thread-mesh visual with a clock and a
 * one-line health summary, centered (rotation-safe). Returns the screen root. */
lv_obj_t *br_m5tab5_home_build_ambient(lv_obj_t *parent);

/* Start/stop the mesh animation + clock refresh. Driven by the inactivity controller: active while the
 * ambient screen is shown and the backlight is on; paused otherwise (saves power on the small battery).
 * Takes no lock — call from a context that already holds the display lock. */
void br_m5tab5_home_set_active(bool active);

/* Number of device nodes drawn in the mesh (clamped). Fed by the data layer in a later phase. */
void br_m5tab5_home_set_device_count(int count);

/* Set the ambient health line (text + status color). Fed by the data layer in a later phase. */
void br_m5tab5_home_set_health(br_health_t level, const char *text);

#ifdef __cplusplus
} /* extern "C" */
#endif
