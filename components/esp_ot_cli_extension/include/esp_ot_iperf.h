/*
 * SPDX-FileCopyrightText: 2021-2022 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <stdint.h>
#include <openthread/error.h>

#ifdef __cplusplus
extern "C" {
#endif
/**
 * @brief User command "iperf" process.
 *
 */
otError esp_ot_process_iperf(void *aContext, uint8_t aArgsLength, char *aArgs[]);

/**
 * default length to fit into a single 15.4 packet
 */
#define OT_IPERF_DEFAULT_LEN 81

#define OT_IPERF_MAX_NUMS 4
typedef struct ot_iperf_para {
    uint8_t run;
    uint8_t stop;
    int order;
    uint32_t interval;
    uint32_t time;
    uint32_t length;
    uint16_t local_port;
    uint16_t remote_port;
    char remote_ipaddr[50];
    uint64_t data_nums;
} OT_IPERF_PARA;

#ifdef __cplusplus
}
#endif
