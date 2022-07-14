/*
 * SPDX-FileCopyrightText: 2021-2022 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: CC0-1.0
 *
 * OpenThread Command Line Example
 *
 * This example code is in the Public Domain (or CC0 licensed, at your option.)
 *
 * Unless required by applicable law or agreed to in writing, this
 * software is distributed on an "AS IS" BASIS, WITHOUT WARRANTIES OR
 * CONDITIONS OF ANY KIND, either express or implied.
 */

#pragma once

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