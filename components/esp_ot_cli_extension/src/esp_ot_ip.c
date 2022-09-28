/*
 * SPDX-FileCopyrightText: 2021-2022 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "esp_ot_ip.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "esp_netif_types.h"
#include "esp_openthread_netif_glue.h"
#include "esp_ot_cli_extension.h"
#include "stdlib.h"
#include "string.h"
#include "freertos/portmacro.h"
#include "lwip/inet.h"
#include "lwip/netif.h"
#include "openthread/cli.h"

static void print_ip_address(void)
{
    struct netif *netif;
    NETIF_FOREACH(netif)
    {
        printf("netif: %c%c\n", netif->name[0], netif->name[1]);
        if (netif_is_up(netif) && netif_is_link_up(netif)) {
            for (int i = 0; i < LWIP_IPV6_NUM_ADDRESSES; i++) {
                if (netif->ip6_addr_state[i]) {
                    printf("%c%c inet6: %s %d\n", netif->name[0], netif->name[1],
                           inet6_ntoa(*ip_2_ip6(&netif->ip6_addr[i])), netif->ip6_addr_state[i]);
                }
            }
        } else {
            printf("down\n");
        }
    }
}

ESP_EVENT_DECLARE_BASE(OT_CLI_EVENT);
void esp_ot_add_ip(ip_event_add_ip6_t *add_addr, const char *if_name)
{
    struct netif *netif;
    NETIF_FOREACH(netif)
    {
        if (netif_is_up(netif) && netif_is_link_up(netif)) {
            if (if_name[0] == netif->name[0] && if_name[1] == netif->name[1]) {
                break;
            }
        }
    }

    if (netif == NULL) {
        otCliOutputFormat("no such netif: %s\n", if_name);
        return;
    }

    if (strcmp(if_name, "ot") == 0) {
        bool is_multicast = (add_addr->addr.addr[0] & 0xff) == 0xff;
        if (is_multicast) {
            esp_event_post(OPENTHREAD_EVENT, OPENTHREAD_EVENT_MULTICAST_GROUP_JOIN, add_addr, sizeof(*add_addr), 0);
        } else {
            esp_event_post(OPENTHREAD_EVENT, OPENTHREAD_EVENT_GOT_IP6, add_addr, sizeof(*add_addr), portMAX_DELAY);
        }
    } else if (strcmp(if_name, "st") == 0) {
        esp_event_post(OT_CLI_EVENT, OT_CLI_EVENT_IP_ADD_ADDRESS, add_addr, sizeof(*add_addr), portMAX_DELAY);
    } else {
        otCliOutputFormat("no such netif: %s\n", if_name);
    }
}

void esp_ot_del_ip(ip_event_add_ip6_t *add_addr, const char *if_name)
{
    // Todo: determine if netif is up and connected
    // netif_is_up(netif) && netif_is_link_up(netif)
    if (strcmp(if_name, "ot") == 0) {
        bool is_multicast = (add_addr->addr.addr[0] & 0xff) == 0xff;
        if (is_multicast) {
            esp_event_post(OPENTHREAD_EVENT, OPENTHREAD_EVENT_MULTICAST_GROUP_LEAVE, add_addr, sizeof(*add_addr), 0);
        } else {
            esp_event_post(OPENTHREAD_EVENT, OPENTHREAD_EVENT_LOST_IP6, add_addr, sizeof(*add_addr), portMAX_DELAY);
        }
    } else if (strcmp(if_name, "st") == 0) {
        esp_event_post(OT_CLI_EVENT, OT_CLI_EVENT_IP_DELETE_ADDRESS, add_addr, sizeof(*add_addr), portMAX_DELAY);
    } else {
        otCliOutputFormat("no such netif: %s\n", if_name);
    }
}

otError esp_ot_process_ip(void *aContext, uint8_t aArgsLength, char *aArgs[])
{
    (void)(aContext);
    if (aArgsLength == 0) {
        otCliOutputFormat("---ip parameter---\n");
        otCliOutputFormat("-p                  :     print all ip on each net interface\n");
        otCliOutputFormat("-a <addr> dev <if>        :     add a address to the net interface\n");
        otCliOutputFormat("-d <del> dev <if>        :     delete a address to the net interface\n");
    } else {
        if (strcmp(aArgs[0], "-p") == 0) {
            print_ip_address();
        } else if (strcmp(aArgs[0], "-a") == 0 && strcmp(aArgs[2], "dev") == 0) {
            char dest_addr[128];
            strncpy(dest_addr, aArgs[1], strlen(aArgs[1]) + 1);
            ip_event_add_ip6_t add_addr;
            inet6_aton(dest_addr, &add_addr.addr);
            esp_ot_add_ip(&add_addr, aArgs[3]);
        } else if (strcmp(aArgs[0], "-d") == 0 && strcmp(aArgs[2], "dev") == 0) {
            char dest_addr[128];
            strncpy(dest_addr, aArgs[1], strlen(aArgs[1]));
            ip_event_add_ip6_t add_addr;
            inet6_aton(dest_addr, &add_addr.addr);
            esp_ot_del_ip(&add_addr, aArgs[3]);
        } else {
            otCliOutputFormat("Invalid args\n");
            return OT_ERROR_INVALID_ARGS;
        }
    }
    return OT_ERROR_NONE;
}
