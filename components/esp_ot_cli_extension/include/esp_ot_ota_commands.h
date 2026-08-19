/*
 * SPDX-FileCopyrightText: 2022 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#ifdef __cplusplus
extern "C" {
#endif

int esp_openthread_process_ota_command(int argc, char **argv);

void esp_set_ota_server_cert(const char *cert);

#ifdef __cplusplus
} /* extern "C" */
#endif
