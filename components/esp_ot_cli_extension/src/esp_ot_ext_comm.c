/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "esp_ot_cli_extension.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>

#include "esp_openthread_ext_comm.h"
#include "lwip/inet.h"
#include "lwip/sockets.h"
#include "openthread/cli.h"

static void ext_comm_print_dataset(const otOperationalDatasetTlvs *dataset)
{
    static const char kHex[] = "0123456789abcdef";
    char hex[OT_OPERATIONAL_DATASET_MAX_LENGTH * 2 + 1];

    for (uint8_t index = 0; index < dataset->mLength; index++) {
        hex[2 * index] = kHex[dataset->mTlvs[index] >> 4];
        hex[2 * index + 1] = kHex[dataset->mTlvs[index] & 0x0f];
    }
    hex[dataset->mLength * 2] = '\0';
    otCliOutputFormat("%s\r\n", hex);
}

static const char *ext_comm_state_to_string(esp_openthread_ext_comm_state_t state)
{
    switch (state) {
    case ESP_OPENTHREAD_EXT_COMM_STATE_DISCONNECTED:
        return "disconnected";
    case ESP_OPENTHREAD_EXT_COMM_STATE_CONNECTING:
        return "connecting";
    case ESP_OPENTHREAD_EXT_COMM_STATE_CONNECTED:
        return "connected";
    case ESP_OPENTHREAD_EXT_COMM_STATE_FAILED:
        return "failed";
    default:
        return "unknown";
    }
}

static otError ext_comm_process_seclink(uint8_t aArgsLength, char *aArgs[])
{
    char *end = NULL;
    unsigned long port;
    struct in_addr ipv4_destination;
    struct in6_addr ipv6_destination;
    esp_ip_addr_t destination;
    esp_err_t err;

    if (aArgsLength == 0) {
        otCliOutputFormat("extcomm seclink connect <tap> <ip> <port>\r\n");
        otCliOutputFormat("extcomm seclink status\r\n");
        return OT_ERROR_NONE;
    }
    if (strcmp(aArgs[0], "status") == 0 && aArgsLength == 1) {
        otCliOutputFormat("ePSKc DTLS: %s\r\n", ext_comm_state_to_string(esp_openthread_ext_comm_get_state()));
        return OT_ERROR_NONE;
    }
    if (strcmp(aArgs[0], "connect") != 0 || aArgsLength != 4) {
        return OT_ERROR_INVALID_ARGS;
    }
    if (inet_pton(AF_INET, aArgs[2], &ipv4_destination) == 1) {
        destination.type = ESP_IPADDR_TYPE_V4;
        destination.u_addr.ip4.addr = ipv4_destination.s_addr;
    } else if (inet_pton(AF_INET6, aArgs[2], &ipv6_destination) == 1) {
        destination.type = ESP_IPADDR_TYPE_V6;
        memcpy(destination.u_addr.ip6.addr, &ipv6_destination, sizeof(destination.u_addr.ip6.addr));
        destination.u_addr.ip6.zone = 0;
    } else {
        otCliOutputFormat("extcomm seclink connect failed: invalid IPv4 or IPv6 address\r\n");
        return OT_ERROR_INVALID_ARGS;
    }

    errno = 0;
    port = strtoul(aArgs[3], &end, 10);
    if (errno || !end || *end != '\0' || port == 0 || port > UINT16_MAX) {
        return OT_ERROR_INVALID_ARGS;
    }

    err = esp_openthread_ext_comm_connect(aArgs[1], &destination, (uint16_t)port);
    if (err == ESP_ERR_TIMEOUT) {
        return OT_ERROR_BUSY;
    }
    if (err != ESP_OK) {
        return OT_ERROR_FAILED;
    }
    if (destination.type == ESP_IPADDR_TYPE_V6) {
        otCliOutputFormat("ePSKc DTLS connecting to [%s]:%u\r\n", aArgs[2], (unsigned)port);
    } else {
        otCliOutputFormat("ePSKc DTLS connecting to %s:%u\r\n", aArgs[2], (unsigned)port);
    }
    return OT_ERROR_NONE;
}

static otError ext_comm_process_get(uint8_t aArgsLength, char *aArgs[])
{
    otOperationalDatasetTlvs dataset;
    esp_err_t err;

    if (aArgsLength != 1 || strcmp(aArgs[0], "active_dataset") != 0) {
        otCliOutputFormat("extcomm get active_dataset\r\n");
        return OT_ERROR_INVALID_ARGS;
    }

    err = esp_openthread_ext_comm_get_active_dataset(&dataset);
    if (err == ESP_ERR_INVALID_STATE) {
        return OT_ERROR_INVALID_STATE;
    }
    if (err == ESP_ERR_TIMEOUT) {
        return OT_ERROR_BUSY;
    }
    if (err != ESP_OK) {
        return OT_ERROR_FAILED;
    }
    ext_comm_print_dataset(&dataset);
    return OT_ERROR_NONE;
}

otError esp_ot_process_extcomm(void *aContext, uint8_t aArgsLength, char *aArgs[])
{
    (void)aContext;

    if (aArgsLength == 0) {
        otCliOutputFormat("extcomm seclink connect <tap> <ip> <port>\r\n");
        otCliOutputFormat("extcomm seclink status\r\n");
        otCliOutputFormat("extcomm get active_dataset\r\n");
        return OT_ERROR_NONE;
    }
    if (strcmp(aArgs[0], "seclink") == 0) {
        return ext_comm_process_seclink(aArgsLength - 1, &aArgs[1]);
    }
    if (strcmp(aArgs[0], "get") == 0) {
        return ext_comm_process_get(aArgsLength - 1, &aArgs[1]);
    }
    return OT_ERROR_INVALID_ARGS;
}
