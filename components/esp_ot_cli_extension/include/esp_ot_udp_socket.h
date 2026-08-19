/*
 * SPDX-FileCopyrightText: 2021-2022 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "lwip/sockets.h"

#ifdef __cplusplus
extern "C" {
#endif

#define UDP_CLIENT_SEND_BIT BIT0
#define UDP_CLIENT_CLOSE_BIT BIT1
#define UDP_SERVER_BIND_BIT BIT0
#define UDP_SERVER_SEND_BIT BIT1
#define UDP_SERVER_CLOSE_BIT BIT2

/**
 * @brief User command "mcast" process.
 *
 */
int esp_ot_process_mcast_group(int argc, char **argv);

/**
 * @brief User command "udpsockserver" process.
 *
 */
int esp_ot_process_udp_server(int argc, char **argv);

/**
 * @brief User command "udpsockclient" process.
 *
 */
int esp_ot_process_udp_client(int argc, char **argv);

typedef struct send_meaasge {
    int port;
    char ipaddr[128];
    char message[128];
} SEND_MESSAGE;

typedef struct udp_server {
    int exist;
    int sock;
    int local_port;
    char local_ipaddr[128];
    struct ifreq ifr;
    SEND_MESSAGE messagesend;
} UDP_SERVER;

typedef struct udp_client {
    int exist;
    int sock;
    int local_port;
    char local_ipaddr[128];
    struct ifreq ifr;
    SEND_MESSAGE messagesend;
} UDP_CLIENT;

/**
 * @brief Get the Interface name struct.
 *
 * @param[in] name_input    The name of Interface.
 * @param[out] ifr          Interface name struct.
 *
 * @return
 *      - ESP_OK on success in getting the Interface name struct.
 */
esp_err_t socket_get_netif_impl_name(char *name_input, struct ifreq *ifr);

/**
 * @brief Bind the socket to Interface.
 *
 * @param[in] sock  The socket.
 * @param[in] ifr   Interface name struct.
 *
 * @return
 *      - ESP_OK on success in binding the socket to the Interface.
 *      - ESP_FAIL on failure in binding the socket to the Interface.
 */
esp_err_t socket_bind_interface(int sock, struct ifreq *ifr);

#ifdef __cplusplus
}
#endif
