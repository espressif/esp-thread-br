/*
 * SPDX-FileCopyrightText: 2023 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <esp_err.h>

#ifdef __cplusplus
extern "C" {
#endif
/**
 * @brief User command "heapdiag" process.
 *
 */
int esp_ot_process_heap_diag(int argc, char **argv);

/**
 * @brief Initialize heap diag. This function will initialize heap trace standalone and start heap trace
 *        if CONFIG_HEAP_TRACE_STANDALONE is selected.
 *
 */
esp_err_t esp_ot_heap_diag_init(void);

#ifdef __cplusplus
}
#endif
