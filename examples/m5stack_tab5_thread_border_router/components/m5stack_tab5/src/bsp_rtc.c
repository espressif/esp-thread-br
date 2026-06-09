/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * RX8130CE RTC driver (C port of the M5Tab5 reference firmware's rx8130 class).
 * Datasheet: https://download.epsondevice.com/td/pdf/app/RX8130CE_en.pdf
 */

#include "bsp/m5stack_tab5.h"
#include "bsp/rtc.h"

#include "esp_log.h"
#include <string.h>
#include "driver/i2c_master.h"

#define RX8130_ADDR 0x32
#define RX8130_REG_SEC 0x10 /* SEC,MIN,HOUR,WDAY,MDAY,MONTH,YEAR are 7 consecutive regs */
#define RX8130_REG_FLAG 0x1D
#define RX8130_REG_CTRL0 0x1E
#define RX8130_REG_CTRL1 0x1F

#define RX8130_FLAG_VLF (1 << 1) /* voltage-low: power was lost, time is invalid */
#define RX8130_CTRL0_STOP (1 << 6)

static const char *TAG = "bsp_rtc";
static i2c_master_dev_handle_t s_dev = NULL;

static uint8_t bcd2dec(uint8_t v)
{
    return (uint8_t)((v >> 4) * 10 + (v & 0x0f));
}

static uint8_t dec2bcd(uint8_t v)
{
    return (uint8_t)(((v / 10) << 4) + (v % 10));
}

static esp_err_t rtc_read(uint8_t reg, uint8_t *buf, size_t len)
{
    return i2c_master_transmit_receive(s_dev, &reg, 1, buf, len, 1000);
}

static esp_err_t rtc_write(uint8_t reg, const uint8_t *buf, size_t len)
{
    uint8_t tmp[8];
    if (len > sizeof(tmp) - 1) {
        return ESP_ERR_INVALID_ARG;
    }
    tmp[0] = reg;
    memcpy(&tmp[1], buf, len);
    return i2c_master_transmit(s_dev, tmp, len + 1, 1000);
}

static esp_err_t rtc_read8(uint8_t reg, uint8_t *v)
{
    return rtc_read(reg, v, 1);
}

static esp_err_t rtc_write8(uint8_t reg, uint8_t v)
{
    return rtc_write(reg, &v, 1);
}

esp_err_t bsp_rtc_init(void)
{
    if (s_dev) {
        return ESP_OK;
    }
    i2c_master_bus_handle_t bus = bsp_i2c_get_handle();
    if (!bus) {
        return ESP_FAIL;
    }
    i2c_device_config_t cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = RX8130_ADDR,
        .scl_speed_hz = 400000,
    };
    esp_err_t err = i2c_master_bus_add_device(bus, &cfg, &s_dev);
    if (err != ESP_OK) {
        s_dev = NULL;
        return err;
    }

    uint8_t flag = 0;
    if (rtc_read8(RX8130_REG_FLAG, &flag) != ESP_OK) {
        ESP_LOGW(TAG, "RX8130 not responding");
        return ESP_FAIL;
    }

    /* Enable the battery-backup switchover (CTRL1 bits 4,5) so the supercap keeps time across resets. */
    uint8_t ctrl1 = 0;
    rtc_read8(RX8130_REG_CTRL1, &ctrl1);
    ctrl1 |= (1 << 4) | (1 << 5);
    rtc_write8(RX8130_REG_CTRL1, ctrl1);

    ESP_LOGI(TAG, "RX8130 ready (flag=0x%02x%s)", flag, (flag & RX8130_FLAG_VLF) ? ", VLF: time unset" : "");
    return ESP_OK;
}

esp_err_t bsp_rtc_get_time(struct tm *out)
{
    if (!s_dev || !out) {
        return ESP_FAIL;
    }
    uint8_t flag = 0;
    esp_err_t err = rtc_read8(RX8130_REG_FLAG, &flag);
    if (err != ESP_OK) {
        return err;
    }
    if (flag & RX8130_FLAG_VLF) {
        return ESP_ERR_INVALID_STATE; /* power was lost; no valid time */
    }

    uint8_t d[7];
    err = rtc_read(RX8130_REG_SEC, d, sizeof(d));
    if (err != ESP_OK) {
        return err;
    }
    memset(out, 0, sizeof(*out));
    out->tm_sec = bcd2dec(d[0] & 0x7f);
    out->tm_min = bcd2dec(d[1] & 0x7f);
    out->tm_hour = bcd2dec(d[2] & 0x3f);
    out->tm_wday = bcd2dec(d[3] & 0x07);
    out->tm_mday = bcd2dec(d[4] & 0x3f);
    out->tm_mon = (int)bcd2dec(d[5] & 0x1f) - 1; /* RTC months are 1-12, struct tm is 0-11 */
    out->tm_year = bcd2dec(d[6]) + 100;          /* RTC holds 2-digit year of 2000.. */
    return ESP_OK;
}

esp_err_t bsp_rtc_set_time(const struct tm *t)
{
    if (!s_dev || !t) {
        return ESP_FAIL;
    }
    uint8_t ctrl0 = 0;

    /* Hold the clock while updating the calendar registers. */
    rtc_read8(RX8130_REG_CTRL0, &ctrl0);
    rtc_write8(RX8130_REG_CTRL0, ctrl0 | RX8130_CTRL0_STOP);

    /* Register layout from RX8130_REG_SEC: SEC, MIN, HOUR, WDAY, MDAY, MONTH, YEAR. */
    uint8_t regs[7] = {
        dec2bcd((uint8_t)t->tm_sec),          dec2bcd((uint8_t)t->tm_min),  dec2bcd((uint8_t)t->tm_hour),
        dec2bcd((uint8_t)t->tm_wday),         dec2bcd((uint8_t)t->tm_mday), dec2bcd((uint8_t)(t->tm_mon + 1)),
        dec2bcd((uint8_t)(t->tm_year % 100)),
    };
    esp_err_t err = rtc_write(RX8130_REG_SEC, regs, sizeof(regs));

    rtc_read8(RX8130_REG_CTRL0, &ctrl0);
    rtc_write8(RX8130_REG_CTRL0, ctrl0 & ~RX8130_CTRL0_STOP);

    /* Clear the power-loss flag so the time now reads as valid. */
    uint8_t flag = 0;
    rtc_read8(RX8130_REG_FLAG, &flag);
    rtc_write8(RX8130_REG_FLAG, (uint8_t)(flag & ~RX8130_FLAG_VLF));
    return err;
}
