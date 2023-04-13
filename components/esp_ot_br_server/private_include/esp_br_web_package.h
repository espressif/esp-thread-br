/*
 * SPDX-FileCopyrightText: 2022 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#ifdef __cplusplus
extern "C" {
#endif

#include "esp_br_web_library.h"

#define WEB_PACKAGE_PACKAGE_VERSION_NUMBER "v1.0.0"
#define WEB_PACKAGE_VERSION_MAX_SIZE 10
typedef struct web_data_package {
    char version[WEB_PACKAGE_VERSION_MAX_SIZE];
    char *content;
} web_data_package_t;

esp_err_t verify_ot_server_package(cJSON *root);

cJSON *encode_thread_status_package(void);
esp_err_t decode_thread_status_package(web_data_package_t *arg);

cJSON *encode_available_thread_networks_package(void);
esp_err_t decode_available_thread_networks_package(web_data_package_t *arg);

cJSON *form_openthread_network(cJSON *content);
cJSON *thread_network_add_on_mesh_prefix(cJSON *content);
cJSON *thread_network_delete_on_mesh_prefix(cJSON *content);

#ifdef __cplusplus
}
#endif
