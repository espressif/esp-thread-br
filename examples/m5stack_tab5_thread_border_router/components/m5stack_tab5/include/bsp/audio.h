/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "esp_codec_dev.h"
#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Minimal speaker-out audio for the Tab5: I2S TX (48 kHz / 16-bit / mono) into the ES8388 codec.
 * Ported (trimmed to TX only) from the M5Tab5 reference BSP. The NS4150B power amp is enabled
 * separately via bsp_feature_enable(BSP_FEATURE_SPEAKER, ...). */

/* Set up the I2S TX channel + codec data interface. */
esp_err_t bsp_audio_init(void);

/* Create (once) and return the ES8388 speaker codec device, or NULL on failure. */
esp_codec_dev_handle_t bsp_audio_codec_speaker_init(void);

#ifdef __cplusplus
} /* extern "C" */
#endif
