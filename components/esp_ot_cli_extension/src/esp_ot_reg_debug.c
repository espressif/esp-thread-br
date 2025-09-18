/*
 * SPDX-FileCopyrightText: 2022 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "esp_ot_reg_debug.h"

#include "esp_radio_spinel.h"

otError esp_ot_process_reg_debug(void *aContext, uint8_t aArgsLength, char *aArgs[])
{
    (void)(aContext);
    (void)(aArgs);
    if (aArgsLength == 0) {
        esp_radio_spinel_phy_debug();
    }

    return OT_ERROR_NONE;
}
