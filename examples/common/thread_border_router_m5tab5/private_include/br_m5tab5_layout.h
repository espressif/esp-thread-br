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

void br_m5tab5_bsp_init(void);

void br_m5tab5_display_init(void);

void br_m5tab5_create_ui(void);

void br_m5tab5_show_main_page(void);

lv_obj_t *br_m5tab5_get_main_page(void);

#ifdef __cplusplus
} /* extern "C" */
#endif
