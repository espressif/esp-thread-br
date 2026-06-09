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

void setup_inactivity_monitor(void);

void add_touch_event_handler(lv_obj_t *obj);

void set_main_page_reference(lv_obj_t *main_page);

/* Register the home's Ambient<->Glance transitions:
 *   enter_ambient - invoked after DIM_TIMEOUT_S idle: switch the home to its resting/ambient state.
 *   wake          - invoked on the touch that brings the home back to its active state.
 *   screen_off    - invoked after OFF_TIMEOUT_S idle (backlight turned off): pause ambient effects to
 *                   save power (nothing is visible). Any may be NULL. enter_ambient/screen_off run on
 *                   the esp_timer task and wake on the LVGL task; all must take the display lock. */
void set_ambient_callbacks(void (*enter_ambient)(void), void (*wake)(void), void (*screen_off)(void));

void enable_screen_dimming(void);

void disable_screen_dimming(void);

#ifdef __cplusplus
} /* extern "C" */
#endif
