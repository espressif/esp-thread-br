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
 * @brief Create the "Network Status" button (on the shared base page).
 *
 * The caller reparents it onto a page via br_m5tab5_add_btn_to_page(). Tapping it opens a read-only
 * dashboard of the Thread + Wi-Fi state (role, network, channel, PAN ID, RLOC16, IPv6 addresses,
 * Wi-Fi SSID/IP/web-GUI URL) with a Back button and periodic refresh.
 *
 * @return the button, or NULL on failure
 */
lv_obj_t *br_m5tab5_status_button_create(void);

#ifdef __cplusplus
} /* extern "C" */
#endif
