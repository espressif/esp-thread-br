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

#ifdef __cplusplus
} /* extern "C" */
#endif
