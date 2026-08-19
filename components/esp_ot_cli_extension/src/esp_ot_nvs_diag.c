/*
 * SPDX-FileCopyrightText: 2023 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "esp_ot_nvs_diag.h"
#include "esp_check.h"
#include "esp_log.h"
#include "esp_ot_cli_extension.h"
#include "nvs.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "freertos/FreeRTOS.h"

static TaskHandle_t nvs_daemon_task_handle = NULL;
static uint32_t nvs_print_interval = 0;

extern void nvs_dump(const char *partName);

static void nvs_detail_status_print(void)
{
    nvs_dump(NVS_DEFAULT_PART_NAME);
}

void nvs_basic_status_print(void)
{
    nvs_stats_t nvs_stats;
    esp_err_t err = nvs_get_stats(NVS_DEFAULT_PART_NAME, &nvs_stats);
    ESP_RETURN_ON_FALSE(err == ESP_OK, , OT_EXT_CLI_TAG, "Fail to get nvs status");
    printf("namespace count: %u\n", nvs_stats.namespace_count);
    printf("total entries: %u\n", nvs_stats.total_entries);
    printf("available entries: %u\n", nvs_stats.available_entries);
    printf("used entries: %u\n", nvs_stats.used_entries);
    printf("free entries: %u\n", nvs_stats.free_entries);
}

static void nvs_daemon_task_worker(void *pvParameters)
{
    uint32_t interval = *(uint32_t *)(pvParameters);
    while (true) {
        nvs_basic_status_print();
        vTaskDelay(pdMS_TO_TICKS(interval));
    }
}

int esp_ot_process_nvs_diag(int argc, char **argv)
{
    int aArgsLength = argc - 1;
    char **aArgs = argv + 1;

    if (aArgsLength == 0) {
        printf("---nvsdiag parameter---\n");
        printf("status                                   :     print the status of nvs\n");
        printf("detail                                   :     print detailed usage information of nvs\n");
        printf("daemon                                   :     print the status of nvs daemon task\n");
        printf("daemon start <interval>                  :     create the daemon task, print nvs status every "
               "<interval> milliseconds\n");
        printf("daemon stop                              :     delete the daemon task\n");
        printf("---example---\n");
        printf("print the status of nvs                  :     nvsdiag status\n");
        printf("print detailed usage information of nvs  :     nvsdiag detail\n");
        printf("print the status of nvs daemon task      :     nvsdiag daemon\n");
        printf("create a daemon task (interval=1s)       :     nvsdiag daemon start 1000\n");
        printf("delete the daemon task                   :     nvsdiag daemon stop\n");
    } else {
        if (strcmp(aArgs[0], "status") == 0) {
            nvs_basic_status_print();
        } else if (strcmp(aArgs[0], "detail") == 0) {
            nvs_basic_status_print();
            nvs_detail_status_print();
        } else if (strcmp(aArgs[0], "daemon") == 0) {
            if (aArgsLength == 1) {
                printf("nvs daemon task: %s\n", (nvs_daemon_task_handle != NULL) ? "enabled" : "disabled");
            } else if (aArgsLength == 2 && strcmp(aArgs[1], "stop") == 0) {
                if (nvs_daemon_task_handle == NULL) {
                    ESP_LOGE(OT_EXT_CLI_TAG, "nvs daemon task is not running");
                    return 0;
                }
                ESP_LOGI(OT_EXT_CLI_TAG, "Deleting nvs daemon task");
                vTaskDelete(nvs_daemon_task_handle);
                nvs_daemon_task_handle = NULL;
            } else if (aArgsLength == 3 && strcmp(aArgs[1], "start") == 0) {
                if (nvs_daemon_task_handle != NULL) {
                    ESP_LOGE(OT_EXT_CLI_TAG, "nvs daemon task is running");
                    return 0;
                }
                nvs_print_interval = atoi(aArgs[2]);
                ESP_RETURN_ON_FALSE(nvs_print_interval > 0, 1, OT_EXT_CLI_TAG, "Invalid interval");
                nvs_daemon_task_handle = NULL;
                ESP_RETURN_ON_FALSE(pdPASS ==
                                        xTaskCreate(nvs_daemon_task_worker, "nvs_daemon", 4096, &nvs_print_interval, 4,
                                                    &nvs_daemon_task_handle),
                                    1, OT_EXT_CLI_TAG, "Fail to create nvs daemon task");
            } else {
                return 1;
            }
        } else {
            return 1;
        }
    }
    return 0;
}