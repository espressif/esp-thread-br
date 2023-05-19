/*
 * SPDX-FileCopyrightText: 2021-2022 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: CC0-1.0
 *
 * OpenThread Radio Co-Processor (RCP) Example
 *
 * This example code is in the Public Domain (or CC0-1.0 licensed, at your option.)
 *
 * Unless required by applicable law or agreed to in writing, this
 * software is distributed on an "AS IS" BASIS, WITHOUT WARRANTIES OR
 * CONDITIONS OF ANY KIND, either express or implied.
 */

#include <stdio.h>
#include <unistd.h>

#include "esp_check.h"
#include "esp_err.h"
#include "esp_event.h"
#include "esp_mp_transceiver_config.h"
#include "esp_multi_pan.h"
#include "esp_vfs_eventfd.h"
#include "nvs_flash.h"

#if !SOC_IEEE802154_SUPPORTED
#error "RCP is only supported for the SoCs which have IEEE 802.15.4 module"
#endif

#define TAG "mpan_transceiver"

static esp_err_t esp_cable_transceiver_platform_init(esp_multi_pan_platform_config_t *config)
{
    ESP_ERROR_CHECK(esp_multi_pan_transceiver_init(config));
    return ESP_OK;
}

static void esp_cable_transceiver_platform_mainloop()
{
    esp_multi_pan_mainloop_context_t mainloop;
    while (true) {
        FD_ZERO(&mainloop.read_fds);
        FD_ZERO(&mainloop.write_fds);
        FD_ZERO(&mainloop.error_fds);

        mainloop.max_fd = -1;
        mainloop.timeout.tv_sec = 10;
        mainloop.timeout.tv_usec = 0;

        esp_multi_pan_transceiver_update(&mainloop);

        if (select(mainloop.max_fd + 1, &mainloop.read_fds, &mainloop.write_fds, &mainloop.error_fds, NULL) >= 0) {
            esp_multi_pan_transceiver_process(&mainloop);
        }
    }
}
static void esp_cable_transceiver_platform_deinit()
{
    esp_multi_pan_transceiver_deinit();
}

static void esp_multi_pan_tranceiver_task_worker(void *aContext)
{
    esp_multi_pan_platform_config_t config = {
        .radio_config = ESP_MULTI_PAN_DEFAULT_IEEE802154_CONFIG(),
        .host_config = ESP_MULTI_PAN_DEFAULT_HOST_CONFIG(),
        .port_config = ESP_MULTI_PAN_DEFAULT_PORT_CONFIG(),
    };

    ESP_ERROR_CHECK(esp_cable_transceiver_platform_init(&config));

    // Run the main loop
    esp_cable_transceiver_platform_mainloop();

    // Clean up
    esp_vfs_eventfd_unregister();
    esp_cable_transceiver_platform_deinit();
    vTaskDelete(NULL);
}

void app_main(void)
{
    // Used eventfds:
    // * cable_device driver
    esp_vfs_eventfd_config_t eventfd_config = {
        .max_fds = 2,
    };

    ESP_ERROR_CHECK(nvs_flash_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    ESP_ERROR_CHECK(esp_vfs_eventfd_register(&eventfd_config));
    xTaskCreate(esp_multi_pan_tranceiver_task_worker, "transceiver_main", 10240, xTaskGetCurrentTaskHandle(), 5, NULL);
}
