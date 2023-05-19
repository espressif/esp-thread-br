/*
 * SPDX-FileCopyrightText: 2021-2022 Espressif Systems (Shanghai) CO LTD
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

#pragma once

#include "esp_openthread_types.h"
#include "esp_zigbee_core.h"

#define USE_OT_PROTOCOL_STACK CONFIG_IEEE802154_MULTI_PAN_ENABLE_OPENTHREAD
#define USE_ZB_PROTOCOL_STACK CONFIG_IEEE802154_MULTI_PAN_ENABLE_ZBOSS
