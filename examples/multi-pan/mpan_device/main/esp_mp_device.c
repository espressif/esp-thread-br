/*
 * SPDX-FileCopyrightText: 2021-2022 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: CC0-1.0
 *
 * OpenThread Border Router Example
 *
 * This example code is in the Public Domain (or CC0 licensed, at your option.)
 *
 * Unless required by applicable law or agreed to in writing, this
 * software is distributed on an "AS IS" BASIS, WITHOUT WARRANTIES OR
 * CONDITIONS OF ANY KIND, either express or implied.
 */

#include "esp_check.h"
#include "esp_err.h"
#include "esp_event.h"
#include "esp_mp_device_config.h"
#include "esp_ot_config.h"
#include "esp_vfs_eventfd.h"
#include "esp_zb_light.h"
#include "nvs_flash.h"
#include <stdio.h>
#include <string.h>

#if !CONFIG_IEEE802154_MULTI_PAN_ROLE_DEVICE || !CONFIG_IEEE802154_MULTI_PAN_ENABLE
#error "the example required to set MULTI_PAN_ROLE_DEVICE in menuconfig"
#endif

#define TAG "mpan_device"

void app_main(void)
{
    // Used eventfds:
    // * netif
    // * task queue
    // * border router
    // * zb radio
    esp_vfs_eventfd_config_t eventfd_config = {
        .max_fds = 8,
    };
    ESP_ERROR_CHECK(esp_vfs_eventfd_register(&eventfd_config));
    ESP_ERROR_CHECK(nvs_flash_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());

    // Create Task
#if USE_OT_PROTOCOL_STACK && CONFIG_OPENTHREAD_ENABLED
    xTaskCreate(ot_task_worker, "OpenThread_Task", 10240, init_openthread_netif, 5, NULL);
#endif // USE_OT_PROTOCOL_STACK

#if USE_ZB_PROTOCOL_STACK && CONFIG_ZB_ENABLED
    xTaskCreate(zb_task_worker, "Zigbee_Task", 4096, NULL, 5, NULL);
#endif // USE_ZB_PROTOCOL_STACK && CONFIG_ZB_ENABLED
}
