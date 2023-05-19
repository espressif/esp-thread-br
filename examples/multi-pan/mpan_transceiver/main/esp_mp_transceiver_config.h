/*
 * SPDX-FileCopyrightText: 2021-2022 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: CC0-1.0
 *
 * OpenThread Radio Co-Processor (RCP) Example
 *
 * This example code is in the Public Domain (or CC0 licensed, at your option.)
 *
 * Unless required by applicable law or agreed to in writing, this
 * software is distributed on an "AS IS" BASIS, WITHOUT WARRANTIES OR
 * CONDITIONS OF ANY KIND, either express or implied.
 */

#pragma once

#include "esp_multi_pan_types.h"

#define ESP_MULTI_PAN_DEFAULT_IEEE802154_CONFIG() \
    {                                             \
        .radio_mode = COMMON_RADIO_MODE_NATIVE,   \
    }

#if CONFIG_MULTI_PAN_UART_PIN_MANUAL
#define MULTI_PAN_RCP_UART_RX_PIN CONFIG_MULTI_PAN_UART_RX_PIN
#define MULTI_PAN_RCP_UART_TX_PIN CONFIG_MULTI_PAN_UART_TX_PIN
#else
#define MULTI_PAN_RCP_UART_RX_PIN (-1)
#define MULTI_PAN_RCP_UART_TX_PIN (-1)
#endif

#define ESP_MULTI_PAN_DEFAULT_HOST_CONFIG()                           \
    {                                                                 \
        .host_connection_mode = COMMON_HOST_CONNECTION_MODE_RCP_UART, \
        .host_uart_config = {                                         \
            .port = 1,                                                \
            .uart_config =                                            \
                {                                                     \
                    .baud_rate = 460800,                              \
                    .data_bits = UART_DATA_8_BITS,                    \
                    .parity = UART_PARITY_DISABLE,                    \
                    .stop_bits = UART_STOP_BITS_1,                    \
                    .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,            \
                    .rx_flow_ctrl_thresh = 0,                         \
                    .source_clk = UART_SCLK_DEFAULT,                  \
                },                                                    \
            .rx_pin = MULTI_PAN_RCP_UART_RX_PIN,                      \
            .tx_pin = MULTI_PAN_RCP_UART_TX_PIN,                      \
        },                                                            \
    }

#define ESP_MULTI_PAN_DEFAULT_PORT_CONFIG()                                                    \
    {                                                                                          \
        .storage_partition_name = "ot_storage", .netif_queue_size = 10, .task_queue_size = 10, \
    }
