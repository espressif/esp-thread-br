/*
 * SPDX-FileCopyrightText: 2021-2022 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "esp_ot_dut.h"
#include "esp_check.h"
#include "esp_log.h"
#include "esp_netif.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "lwip/inet.h"
#include "openthread/cli.h"

#define TAG "ot-dut"

otError esp_ot_process_dut(void *aContext, uint8_t aArgsLength, char *aArgs[])
{
    if (aArgsLength == 0) {
        otCliOutputFormat("---dut parameter---\n");
        otCliOutputFormat("mac                  :     get mac address\n");
    } else if (strcmp(aArgs[0], "mac") == 0){
        uint8_t mac[6];
        esp_netif_get_mac(esp_netif_get_handle_from_ifkey("WIFI_STA_DEF"), mac);
        for (int i = 0; i < 5; i++) {
            printf("%02x:", mac[i]);
        }
        printf("%02x\n", mac[5]);
    } else {
        otCliOutputFormat("invalid commands\n");
    }
    return OT_ERROR_NONE;
}
