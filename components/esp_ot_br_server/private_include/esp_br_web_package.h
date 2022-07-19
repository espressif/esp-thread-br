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

// define the version of web_package
#define WEB_PACKAGE_VERSION_NUMBER "v1.0.0"
#define WEB_PACKAGE_VERSION_MAX_SIZE 10

// a data package for swap data between server and client.
typedef struct web_data_package {
    char version[WEB_PACKAGE_VERSION_MAX_SIZE];
    char *content;
} web_data_package_t;

esp_err_t verify_web_data_package(cJSON *root);

cJSON *response_thread_status_package(void);

cJSON *response_available_thread_networks_package(void);

cJSON *response_form_openthread_network(cJSON *content);

cJSON *response_thread_network_tolplogy(cJSON *content);

#ifdef __cplusplus
}
#endif


