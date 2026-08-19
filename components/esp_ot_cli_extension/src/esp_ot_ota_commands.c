/*
 * SPDX-FileCopyrightText: 2022 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "esp_ot_ota_commands.h"

#include <stdlib.h>
#include <string.h>

#include "esp_br_http_ota.h"
#include "esp_check.h"
#include "esp_ot_cli_extension.h"
#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/idf_additions.h"

static const char *s_server_cert = NULL;

static void print_help(void)
{
    printf("ota download <server_url>\n");
}

static void ota_image_download_task(void *ctx)
{
    char *url = (char *)ctx;
    esp_err_t err = ESP_OK;
    esp_http_client_config_t config = {
        .url = url,
        .cert_pem = s_server_cert,
        .event_handler = NULL,
        .keep_alive_enable = true,
    };
    err = esp_br_http_ota(&config);
    free(url);
    if (err != ESP_OK) {
        printf("Failed to download image\n");
    } else {
        // OTA succeed, restart.
        esp_restart();
    }
    vTaskDelete(NULL);
}

int esp_openthread_process_ota_command(int argc, char **argv)
{
    int ret = 1;
    int aArgsLength = argc - 1;
    char **aArgs = argv + 1;
    char *url = NULL;

    if (aArgsLength == 0) {
        print_help();
    } else if (strcmp(aArgs[0], "download") == 0) {
        if (aArgsLength != 2) {
            print_help();
            return 1;
        }
        url = strdup(aArgs[1]);
        ESP_RETURN_ON_FALSE(url != NULL, 1, OT_EXT_CLI_TAG, "Failed to duplicate URL");
        ESP_GOTO_ON_FALSE(xTaskCreate(ota_image_download_task, "ota_image_download", 3072, url, 5, NULL) == pdPASS, 1,
                          fail, OT_EXT_CLI_TAG, "Failed to create OTA task");
        return 0;
    } else {
        print_help();
        return 1;
    }
    return 0;

fail:
    free(url);
    return ret;
}

void esp_set_ota_server_cert(const char *cert)
{
    s_server_cert = cert;
}
