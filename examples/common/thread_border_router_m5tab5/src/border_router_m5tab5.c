/*
 * SPDX-FileCopyrightText: 2025 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: CC0-1.0
 *
 */

#include "border_router_m5tab5.h"

#include "br_m5tab5_animation.h"
#include "br_m5tab5_autorotate.h"
#include "br_m5tab5_clock.h"
#include "br_m5tab5_common.h"
#include "br_m5tab5_layout.h"
#include "br_m5tab5_sound.h"

#include "esp_check.h"
#include "esp_err.h"
#include "esp_log.h"
#include "bsp/esp-bsp.h"
#include "driver/i2c_master.h"

/* On the M5Stack Tab5 the on-board ESP32-C6 (Wi-Fi co-processor) power rail (WLAN_PWR_EN) is
 * gated by the second PI4IOE5V6408 IO expander (I2C 0x44), pin P0. The registry BSP's
 * esp_io_expander driver leaves every output pin high-impedance after reset (it never clears
 * the High-Z register), so bsp_feature_enable(BSP_FEATURE_WIFI) sets the pin's level/direction
 * but the pin never actually drives — leaving the C6 unpowered and esp-hosted's SDIO probe
 * timing out. So drive WLAN_PWR_EN directly, the way the M5 reference firmware does:
 * make P0 an output, clear its High-Z bit, then drive it high. */
#define BR_M5TAB5_PI4IOE2_ADDR (0x44)
#define PI4IO_REG_IO_DIR (0x03)         /* 1 = output */
#define PI4IO_REG_OUT_SET (0x05)        /* output level */
#define PI4IO_REG_OUT_H_IM (0x07)       /* 1 = high-impedance */
#define BR_M5TAB5_WLAN_PWR_BIT (1 << 0) /* P0 = WLAN_PWR_EN */

static esp_err_t br_m5tab5_pi4ioe2_update(i2c_master_dev_handle_t dev, uint8_t reg, uint8_t set_mask, uint8_t clr_mask)
{
    uint8_t val = 0;
    ESP_RETURN_ON_ERROR(i2c_master_transmit_receive(dev, &reg, 1, &val, 1, 1000), BR_M5TAB5_TAG,
                        "read IO expander reg 0x%02x", reg);
    val = (uint8_t)((val | set_mask) & (uint8_t)~clr_mask);
    uint8_t buf[2] = {reg, val};
    return i2c_master_transmit(dev, buf, sizeof(buf), 1000);
}

static void ot_br_m5tab5_worker(void *ctx)
{
    br_m5tab5_bsp_init();
    /* Unlike the CoreS3, the Tab5 has no AW9523 Port-C power switch: the Module H2
     * is powered directly through the M-Bus, so no extra power enabling step is needed. */
    br_m5tab5_display_init();
    br_m5tab5_clock_init(); /* RX8130 RTC; the UI clock reads from this (I2C is up via bsp_init) */
    br_m5tab5_sound_init(); /* ES8388 speaker codec for UI chimes (fail-soft if audio HW is absent) */
    boot_animation_start(br_m5tab5_create_ui);

    /* Start IMU-driven screen auto-rotation. The BMI270 I2C init is blocking, so it runs here in the
     * worker task (not the LVGL task). */
    br_m5tab5_autorotate_start();

    vTaskDelete(NULL);
}

esp_err_t border_router_m5tab5_enable_wifi_power(void)
{
    esp_err_t ret = ESP_OK;
    i2c_master_dev_handle_t dev = NULL;

    ESP_RETURN_ON_ERROR(bsp_i2c_init(), BR_M5TAB5_TAG, "Failed to init I2C for Wi-Fi power enable");

    const i2c_device_config_t dev_cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = BR_M5TAB5_PI4IOE2_ADDR,
        .scl_speed_hz = 400000,
    };
    ESP_RETURN_ON_ERROR(i2c_master_bus_add_device(bsp_i2c_get_handle(), &dev_cfg, &dev), BR_M5TAB5_TAG,
                        "Failed to add PI4IOE2 IO expander");

    /* P0 (WLAN_PWR_EN): output, drive (not high-Z), high -> powers the on-board ESP32-C6. */
    ESP_GOTO_ON_ERROR(br_m5tab5_pi4ioe2_update(dev, PI4IO_REG_IO_DIR, BR_M5TAB5_WLAN_PWR_BIT, 0), exit, BR_M5TAB5_TAG,
                      "Failed to set WLAN_PWR_EN as output");
    ESP_GOTO_ON_ERROR(br_m5tab5_pi4ioe2_update(dev, PI4IO_REG_OUT_H_IM, 0, BR_M5TAB5_WLAN_PWR_BIT), exit, BR_M5TAB5_TAG,
                      "Failed to clear WLAN_PWR_EN high-Z");
    ESP_GOTO_ON_ERROR(br_m5tab5_pi4ioe2_update(dev, PI4IO_REG_OUT_SET, BR_M5TAB5_WLAN_PWR_BIT, 0), exit, BR_M5TAB5_TAG,
                      "Failed to drive WLAN_PWR_EN high");
    ESP_LOGI(BR_M5TAB5_TAG, "Enabled on-board ESP32-C6 Wi-Fi power (WLAN_PWR_EN)");

exit:
    i2c_master_bus_rm_device(dev);
    return ret;
}

esp_err_t border_router_m5tab5_init(void)
{
    xTaskCreate(ot_br_m5tab5_worker, "ot_br_m5tab5_main", 8192, NULL, 5, NULL);
    return ESP_OK;
}
