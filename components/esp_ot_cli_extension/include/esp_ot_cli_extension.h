/*
 * SPDX-FileCopyrightText: 2021-2022 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once
#ifdef __cplusplus
extern "C" {
#endif

#include "stdint.h"

typedef enum { OT_CLI_EVENT_IP_ADD_ADDRESS = 0, OT_CLI_EVENT_IP_DELETE_ADDRESS } ot_cli_event_t;

/**
 * @brief Init the custom command.
 *
 */
void esp_cli_custom_command_init(void);

#ifdef __cplusplus
}
#endif
