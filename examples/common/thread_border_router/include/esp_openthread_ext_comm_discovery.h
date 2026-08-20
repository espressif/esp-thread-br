/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include <stdint.h>

#include "esp_err.h"
#include "esp_event.h"
#include "esp_netif_ip_addr.h"
#include "mdns.h"

#ifdef __cplusplus
extern "C" {
#endif

/** Event base for asynchronous external Commissioner peer discovery events. */
ESP_EVENT_DECLARE_BASE(ESP_OPENTHREAD_EXT_COMM_EVENT);

/** Peer discovery event IDs published on ESP_OPENTHREAD_EXT_COMM_EVENT. */
typedef enum {
    ESP_OPENTHREAD_EXT_COMM_EVENT_MESHCOP_DISCOVERED,
    ESP_OPENTHREAD_EXT_COMM_EVENT_MESHCOP_ACTIVE,
    ESP_OPENTHREAD_EXT_COMM_EVENT_MESHCOP_INACTIVE,
    ESP_OPENTHREAD_EXT_COMM_EVENT_MESHCOP_REMOVED,
} esp_openthread_ext_comm_event_id_t;

typedef struct ext_comm_addr {
    esp_ip_addr_t address;
    struct ext_comm_addr *next;
} ext_comm_addr_t;

/**
 * @brief Peer discovery event payload.
 *
 * @note The addresses list is valid until the peer is updated or removed.
 */
typedef struct {
    char instance_name[MDNS_NAME_BUF_LEN];
    char hostname[MDNS_NAME_BUF_LEN];
    uint16_t epskc_port;
    ext_comm_addr_t *addresses;
} esp_openthread_ext_comm_event_data_t;

/** Initialise external Commissioner Border Agent discovery. */
esp_err_t esp_openthread_ext_comm_discovery_init(void);

#ifdef __cplusplus
}
#endif
