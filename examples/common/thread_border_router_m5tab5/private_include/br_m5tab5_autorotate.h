/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: CC0-1.0
 *
 */

#pragma once

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Initialize the BMI270 IMU and start auto-rotating the LVGL display to match how the device
 *        is held (portrait / landscape, both ways).
 *
 * Call once after bsp_display_start_with_config() (the display must support software rotation -- see
 * the .flags.sw_rotate flag in br_m5tab5_bsp_init()). Performs blocking I2C init, so call it from a
 * normal task (not the LVGL task). If the IMU is missing/unresponsive it logs a warning and disables
 * auto-rotation (the screen stays in its default orientation).
 */
void br_m5tab5_autorotate_start(void);

#ifdef __cplusplus
} /* extern "C" */
#endif
