/*
 * SPDX-FileCopyrightText: 2023 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#ifdef __cplusplus
extern "C" {
#endif
/**
 * @brief User command "ip" process.
 *
 */
int esp_ot_process_ip(int argc, char **argv);

typedef enum { UNICAST_DEL, UNICAST_ADD, MULTICAST_DEL, MULTICAST_ADD } action_type;

#ifdef __cplusplus
}
#endif
