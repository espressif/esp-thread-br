/*
 * SPDX-FileCopyrightText: 2025 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: CC0-1.0
 *
 */

#pragma once

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief This function initializes the touchscreen UI for the M5Stack Tab5 Thread Border Router.
 *
 * @return
 *      - ESP_OK on success
 *      - others on failure
 */
esp_err_t border_router_m5tab5_init(void);

/**
 * @brief Power on the on-board ESP32-C6 Wi-Fi co-processor.
 *
 * The M5Stack Tab5 gates the C6 power rail behind an IO-expander pin (BSP_FEATURE_WIFI).
 * This must be called before the Wi-Fi / esp-hosted stack starts, otherwise esp-hosted's
 * SDIO probe of the C6 times out. Safe to call early; it brings up I2C internally.
 *
 * @return
 *      - ESP_OK on success
 *      - others on failure
 */
esp_err_t border_router_m5tab5_enable_wifi_power(void);

#ifdef __cplusplus
} /* extern "C" */
#endif
