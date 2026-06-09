/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "esp_err.h"
#include <time.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Minimal C driver for the Tab5's RX8130CE RTC (I2C @0x32 on the shared BSP bus). Ported from the
 * M5Tab5 reference firmware's rx8130 class. Time fields use struct tm conventions (tm_year = years
 * since 1900, tm_mon = 0-11). */

/* Add the RTC on the existing bsp_i2c bus and enable battery backup. ESP_FAIL if the chip does not
 * respond (then time is simply unavailable; callers fall back to a synced source). */
esp_err_t bsp_rtc_init(void);

/* Read the current time. ESP_OK on success; ESP_ERR_INVALID_STATE if the RTC reports a power-loss
 * (voltage-low flag) and therefore holds no valid time; ESP_FAIL if not initialised. */
esp_err_t bsp_rtc_get_time(struct tm *out);

/* Set the time and clear the power-loss flag so subsequent reads are valid. */
esp_err_t bsp_rtc_set_time(const struct tm *t);

#ifdef __cplusplus
} /* extern "C" */
#endif
