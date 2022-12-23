/*
 * SPDX-FileCopyrightText: 2022 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <stdint.h>
#include <openthread/error.h>

#ifdef __cplusplus
extern "C" {
#endif

#define PRINT_I154_REPORT 0
#define CLEAR_I154_REPORT 1

/**
 * @brief User command "i154txrx" process.
 *
 */
otError esp_i154_process_txrx_report(void *aContext, uint8_t aArgsLength, char *aArgs[]);

#ifdef __cplusplus
}
#endif
