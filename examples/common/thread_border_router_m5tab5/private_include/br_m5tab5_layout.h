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

/* Called when the provisioning UI reports a successful Wi-Fi connection. Runs first-run onboarding
 * (timezone + home name) the very first time, then shows the home; on later changes shows the home. */
void br_m5tab5_on_wifi_provisioned(void);

/* Re-read the configured home name and update the Glance title ("<name>'s Home" or "Smart Home"). */
void br_m5tab5_home_refresh_title(void);

#ifdef __cplusplus
} /* extern "C" */
#endif
