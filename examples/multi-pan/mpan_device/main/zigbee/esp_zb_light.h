/*
 * SPDX-FileCopyrightText: 2021-2023 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: CC0-1.0
 *
 * OpenThread Border Router Example
 *
 * This example code is in the Public Domain (or CC0 licensed, at your option.)
 *
 * Unless required by applicable law or agreed to in writing, this
 * software is distributed on an "AS IS" BASIS, WITHOUT WARRANTIES OR
 * CONDITIONS OF ANY KIND, either express or implied.
 */

#include "esp_zigbee_core.h"
#include "light_driver.h"

/* Zigbee configuration */
#define INSTALLCODE_POLICY_ENABLE false /* enable the install code policy for security */
#define ED_AGING_TIMEOUT ESP_ZB_ED_AGING_TIMEOUT_64MIN
#define ED_KEEP_ALIVE 3000       /* 3000 millisecond */
#define HA_ESP_LIGHT_ENDPOINT 10 /* esp light bulb device endpoint, used to process light controlling commands */
#define ESP_ZB_PRIMARY_CHANNEL_MASK (1l << (CONFIG_IEEE802154_MULTI_PAN_CHANNEL))

#define ESP_ZB_ZED_CONFIG()                                                                     \
    {                                                                                           \
        .esp_zb_role = ESP_ZB_DEVICE_TYPE_ED, .install_code_policy = INSTALLCODE_POLICY_ENABLE, \
        .nwk_cfg.zed_cfg = {                                                                    \
            .ed_timeout = ED_AGING_TIMEOUT,                                                     \
            .keep_alive = ED_KEEP_ALIVE,                                                        \
        },                                                                                      \
    }

#if ((CONFIG_OPENTHREAD_RADIO_NATIVE || CONFIG_ZB_RADIO_NATIVE) && CONFIG_IEEE802154_ENABLED)
#define ESP_ZB_DEFAULT_RADIO_CONFIG()       \
    {                                       \
        .radio_mode = ZB_RADIO_MODE_NATIVE, \
    }
#else
#define ESP_ZB_DEFAULT_RADIO_CONFIG()                      \
    {                                                      \
        .radio_mode = ZB_RADIO_MODE_UART_RCP,              \
        .radio_uart_config = {                             \
            .port = 1,                                     \
            .uart_config =                                 \
                {                                          \
                    .baud_rate = 115200,                   \
                    .data_bits = UART_DATA_8_BITS,         \
                    .parity = UART_PARITY_DISABLE,         \
                    .stop_bits = UART_STOP_BITS_1,         \
                    .flow_ctrl = UART_HW_FLOWCTRL_DISABLE, \
                    .rx_flow_ctrl_thresh = 0,              \
                    .source_clk = UART_SCLK_DEFAULT,       \
                },                                         \
            .rx_pin = 4,                                   \
            .tx_pin = 5,                                   \
        },                                                 \
    }
#endif

#define ESP_ZB_DEFAULT_HOST_CONFIG()                              \
    {                                                             \
        .host_connection_mode = ZB_HOST_CONNECTION_MODE_CLI_UART, \
        .host_uart_config = {                                     \
            .port = 0,                                            \
            .uart_config =                                        \
                {                                                 \
                    .baud_rate = 115200,                          \
                    .data_bits = UART_DATA_8_BITS,                \
                    .parity = UART_PARITY_DISABLE,                \
                    .stop_bits = UART_STOP_BITS_1,                \
                    .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,        \
                    .rx_flow_ctrl_thresh = 0,                     \
                    .source_clk = UART_SCLK_DEFAULT,              \
                },                                                \
            .rx_pin = UART_PIN_NO_CHANGE,                         \
            .tx_pin = UART_PIN_NO_CHANGE,                         \
        },                                                        \
    }

void zb_task_worker(void *pvParameters);
