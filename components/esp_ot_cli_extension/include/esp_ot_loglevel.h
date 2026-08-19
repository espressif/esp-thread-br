/*
 * SPDX-FileCopyrightText: 2023 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#ifdef __cplusplus
extern "C" {
#endif
/**
 * @brief User command "loglevel" process.
 *
 */
int esp_ot_process_logset(int argc, char **argv);

#ifdef __cplusplus
}
#endif
