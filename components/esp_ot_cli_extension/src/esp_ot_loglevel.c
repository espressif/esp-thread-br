/*
 * SPDX-FileCopyrightText: 2023 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "esp_ot_loglevel.h"
#include "esp_check.h"
#include "esp_err.h"
#include "esp_log.h"
#include "esp_ot_cli_extension.h"
#include "string.h"
#include <stdio.h>
#include <stdlib.h>

esp_err_t ext_loglevel_set(const char *tag, const char *level)
{
    int levelset = atoi(level);
    if (levelset < ESP_LOG_NONE || levelset > ESP_LOG_VERBOSE || (levelset == ESP_LOG_NONE && strcmp(level, "0"))) {
        printf("A wrong log level \"%s\"\n", level);
        return ESP_FAIL;
    }
    esp_log_level_set(tag, (esp_log_level_t)levelset);
    return ESP_OK;
}

int esp_ot_process_logset(int argc, char **argv)
{
    int aArgsLength = argc - 1;
    char **aArgs = argv + 1;

    if (aArgsLength == 0) {
        printf("---loglevel---\n");
        printf("set <TAG> <level>                :       set log level of the <TAG> to <level>\n");
        printf("---example---\n");
        printf("loglevel set * 3                 :       set log level of all the tags to INFO\n");
        printf("loglevel set OPENTHREAD 0        :       set log level of OpenThread to None\n");
        printf("loglevel set wifi 4              :       set log level of Wi-Fi to DEBUG\n");
        printf("----Note----\n");
        printf("Support 6 levels         :       0(NONE), 1(ERROR), 2(WARN), 3(INFO), 4(DEBUG), 5(VERBOSE)\n");
        printf("The log level of the tags cannot be bigger than the maximum log level\n");
        printf("You can set the maximum log level via:\n");
        printf("idf.py menuconfig >  Component config---> Log output---> Maximum log verbosity\n");
    } else {
        if (strcmp(aArgs[0], "set") == 0 && aArgsLength == 3) {
            ESP_RETURN_ON_FALSE(ext_loglevel_set(aArgs[1], aArgs[2]) == ESP_OK, 1, OT_EXT_CLI_TAG,
                                "Failed to set log level");
        } else {
            return 1;
        }
    }
    return 0;
}
