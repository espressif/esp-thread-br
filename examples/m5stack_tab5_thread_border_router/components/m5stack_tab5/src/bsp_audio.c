/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 *
 * Speaker-out audio (I2S TX -> ES8388). Trimmed from the M5Tab5 reference BSP: TX/DAC only, no mic.
 */

#include "bsp/audio.h"
#include "bsp/m5stack_tab5.h"

#include "esp_codec_dev_defaults.h"
#include "esp_log.h"
#include "driver/i2s_std.h"

static const char *TAG = "bsp_audio";

static i2s_chan_handle_t s_tx_chan = NULL;
static const audio_codec_data_if_t *s_data_if = NULL;
static esp_codec_dev_handle_t s_codec = NULL;

esp_err_t bsp_audio_init(void)
{
    if (s_data_if) {
        return ESP_OK;
    }

    i2s_chan_config_t chan_cfg = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
    chan_cfg.auto_clear = true;
    esp_err_t err = i2s_new_channel(&chan_cfg, &s_tx_chan, NULL); /* TX only */
    if (err != ESP_OK) {
        return err;
    }

    i2s_std_config_t std_cfg = {
        .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(48000),
        .slot_cfg = I2S_STD_PHILIP_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_MONO),
        .gpio_cfg =
            {
                .mclk = BSP_I2S_MCLK,
                .bclk = BSP_I2S_SCLK,
                .ws = BSP_I2S_LCLK,
                .dout = BSP_I2S_DOUT,
                .din = BSP_I2S_DSIN,
                .invert_flags = {.mclk_inv = false, .bclk_inv = false, .ws_inv = false},
            },
    };
    err = i2s_channel_init_std_mode(s_tx_chan, &std_cfg);
    if (err != ESP_OK) {
        return err;
    }
    err = i2s_channel_enable(s_tx_chan);
    if (err != ESP_OK) {
        return err;
    }

    audio_codec_i2s_cfg_t i2s_cfg = {
        .port = I2S_NUM_0,
        .tx_handle = s_tx_chan,
        .rx_handle = NULL,
    };
    s_data_if = audio_codec_new_i2s_data(&i2s_cfg);
    return s_data_if ? ESP_OK : ESP_FAIL;
}

esp_codec_dev_handle_t bsp_audio_codec_speaker_init(void)
{
    if (s_codec) {
        return s_codec;
    }
    if (!s_data_if && bsp_audio_init() != ESP_OK) {
        ESP_LOGW(TAG, "I2S init failed");
        return NULL;
    }

    i2c_master_bus_handle_t bus = bsp_i2c_get_handle();
    audio_codec_i2c_cfg_t i2c_cfg = {
        .port = 0,
        .addr = ES8388_CODEC_DEFAULT_ADDR,
        .bus_handle = bus,
    };
    const audio_codec_ctrl_if_t *ctrl_if = audio_codec_new_i2c_ctrl(&i2c_cfg);
    if (!ctrl_if) {
        ESP_LOGW(TAG, "ES8388 I2C ctrl init failed");
        return NULL;
    }

    es8388_codec_cfg_t es_cfg = {
        .ctrl_if = ctrl_if,
        .codec_mode = ESP_CODEC_DEV_WORK_MODE_DAC,
        .master_mode = false,
        .pa_pin = -1, /* NS4150B amp enabled separately via BSP_FEATURE_SPEAKER */
    };
    const audio_codec_if_t *es_dev = es8388_codec_new(&es_cfg);
    if (!es_dev) {
        ESP_LOGW(TAG, "ES8388 codec init failed");
        return NULL;
    }

    esp_codec_dev_cfg_t dev_cfg = {
        .dev_type = ESP_CODEC_DEV_TYPE_OUT,
        .codec_if = es_dev,
        .data_if = s_data_if,
    };
    s_codec = esp_codec_dev_new(&dev_cfg);
    return s_codec;
}
