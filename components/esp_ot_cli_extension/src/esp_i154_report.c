/*
 * SPDX-FileCopyrightText: 2022 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "esp_i154_report.h"
#include "esp_ieee802154.h"
#include "esp_openthread.h"
#include "openthread/cli.h"

otError esp_i154_process_txrx_report(void *aContext, uint8_t aArgsLength, char *aArgs[])
{
    if (aArgsLength == 0) {
        otCliOutputFormat("---i154txrx parameter---\n");
        otCliOutputFormat("print    :     print report\n");
        otCliOutputFormat("clear    :     clear report\n");
    } else if (strcmp(aArgs[0], "print") == 0) {
        esp_i154_report(PRINT_I154_REPORT);
    } else if (strcmp(aArgs[0], "clear") == 0) {
        esp_i154_report(CLEAR_I154_REPORT);
    } else {
        otCliOutputFormat("invalid commands\n");
    }
    return OT_ERROR_NONE;
}
