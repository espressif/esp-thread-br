/*
 * SPDX-FileCopyrightText: 2021-2022 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "esp_ot_iperf.h"
#include "esp_check.h"
#include "esp_log.h"
#include "esp_ot_cli_extension.h"
#include "esp_timer.h"
#include "iperf.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "lwip/inet.h"
#include "lwip/sockets.h"
#include "openthread/cli.h"

#define IPERF_UDP_TX_LEN (1470)
#define IPERF_UDP_RX_LEN (16 << 10)
#define IPERF_TCP_TX_LEN (16 << 10)
#define IPERF_TCP_RX_LEN (16 << 10)

static char s_dest_ip_addr[50];
static int iperf_group[OT_IPERF_MAX_NUMS];
static OT_IPERF_PARA *iperf_run[OT_IPERF_MAX_NUMS];

SemaphoreHandle_t Xsemaphore_iperf_join = NULL;
SemaphoreHandle_t Xsemaphore_iperf[OT_IPERF_MAX_NUMS];

int join_iperf_group(OT_IPERF_PARA *iperf_parameters)
{
    int order = -1;
    xSemaphoreTake(Xsemaphore_iperf_join, portMAX_DELAY);
    for (int i = 0; i < OT_IPERF_MAX_NUMS; i++) {
        if (iperf_group[i] == 0 && iperf_run[i] == NULL) {
            iperf_group[i] = 1;
            iperf_run[i] = iperf_parameters;
            order = i;
            break;
        }
    }
    xSemaphoreGive(Xsemaphore_iperf_join);
    return order;
}

void quit_iperf_group(int order)
{
    xSemaphoreTake(Xsemaphore_iperf_join, portMAX_DELAY);
    iperf_group[order] = 0;
    iperf_run[order] = NULL;
    xSemaphoreGive(Xsemaphore_iperf_join);
}

static void ot_iperf_report_task(void *pvParameters)
{
    OT_IPERF_PARA *iperf_parameters = (OT_IPERF_PARA *)pvParameters;
    double average = 0.0;
    double actual_bandwidth = 0;
    uint32_t interval = iperf_parameters->interval;
    uint32_t real_time = 0;
    uint32_t time = iperf_parameters->time;
    TickType_t delay_interval = (interval * 1000) / portTICK_PERIOD_MS;
    int order = iperf_parameters->order;
    while (!(iperf_parameters->stop)) {
        vTaskDelay(delay_interval);
        actual_bandwidth = (iperf_parameters->data_nums / 1024.0 * 8) / interval;
        average = ((average * real_time) + (actual_bandwidth * interval)) / (real_time + interval);
        printf("order%d  %4lu-%4lu sec       %.2f Kbits/sec\n", order, real_time, real_time + interval,
               actual_bandwidth);
        real_time += interval;
        xSemaphoreTake(Xsemaphore_iperf[order], portMAX_DELAY);
        iperf_parameters->data_nums = 0;
        xSemaphoreGive(Xsemaphore_iperf[order]);
        if (real_time >= time) {
            xSemaphoreTake(Xsemaphore_iperf[order], portMAX_DELAY);
            iperf_parameters->run = 0;
            xSemaphoreGive(Xsemaphore_iperf[order]);
            break;
        }
    }
    if (iperf_parameters->run) {
        xSemaphoreTake(Xsemaphore_iperf[order], portMAX_DELAY);
        iperf_parameters->run = 0;
        xSemaphoreGive(Xsemaphore_iperf[order]);
    } else {
        printf("order%d  %4d-%4ld sec       %.2f Kbits/sec\n", iperf_parameters->order, 0, time, average);
    }
    vTaskDelete(NULL);
}

static void ot_tcp_client_iperf_task(void *pvParameters)
{
    esp_err_t ret = ESP_OK;
    int err = 0;
    int sock_created = 0;
    OT_IPERF_PARA *iperf_parameters = (OT_IPERF_PARA *)pvParameters;
    struct sockaddr_in6 dest_addr = {0};
    int sock = -1;

    iperf_parameters->order = join_iperf_group(iperf_parameters);
    ESP_GOTO_ON_FALSE((iperf_parameters->order >= 0), ESP_FAIL, exit, OT_EXT_CLI_TAG, "Too many iperf members");

    inet6_aton(iperf_parameters->remote_ipaddr, &dest_addr.sin6_addr);
    dest_addr.sin6_family = AF_INET6;
    dest_addr.sin6_port = htons(iperf_parameters->remote_port);

    inet_ntop(AF_INET6, &dest_addr.sin6_addr, iperf_parameters->remote_ipaddr, sizeof(iperf_parameters->remote_ipaddr));

    sock = socket(AF_INET6, SOCK_STREAM, IPPROTO_IPV6);
    ESP_GOTO_ON_FALSE((sock >= 0), ESP_FAIL, exit, OT_EXT_CLI_TAG, "Unable to create socket: errno %d", errno);
    sock_created = 1;

    ESP_LOGI(OT_EXT_CLI_TAG, "Socket created, connecting to %s:%d", iperf_parameters->remote_ipaddr,
             iperf_parameters->remote_port);
    err = connect(sock, (struct sockaddr *)&dest_addr, sizeof(struct sockaddr_in6));
    ESP_GOTO_ON_FALSE((err == 0), ESP_FAIL, exit, OT_EXT_CLI_TAG, "Socket unable to connect: errno %d", errno);
    ESP_LOGI(OT_EXT_CLI_TAG, "Successfully connected");

    uint32_t want_len = iperf_parameters->length;
    char *send_buffer = malloc(want_len);
    ESP_GOTO_ON_FALSE((send_buffer != NULL), ESP_FAIL, exit, OT_EXT_CLI_TAG, "Not enough memory");

    if (pdPASS != xTaskCreate(ot_iperf_report_task, "ot_iperf_report", 4096, iperf_parameters, 4, NULL)) {
        err = -1;
    }
    ESP_GOTO_ON_FALSE((err != -1), ESP_FAIL, exit, OT_EXT_CLI_TAG, "ot TCP client iperf report task not create");

    xSemaphoreTake(Xsemaphore_iperf[iperf_parameters->order], portMAX_DELAY);
    iperf_parameters->run = 1;
    xSemaphoreGive(Xsemaphore_iperf[iperf_parameters->order]);
    while (iperf_parameters->run) {
        int32_t len = send(sock, send_buffer, want_len, 0);
        if (len > 0) {
            xSemaphoreTake(Xsemaphore_iperf[iperf_parameters->order], portMAX_DELAY);
            iperf_parameters->data_nums += len;
            xSemaphoreGive(Xsemaphore_iperf[iperf_parameters->order]);
        }
    }
    free(send_buffer);

exit:
    if (sock_created) {
        shutdown(sock, 0);
        close(sock);
    }
    if (ret != ESP_OK) {
        ESP_LOGE(OT_EXT_CLI_TAG, "Fail to create ot TCP client iperf");
    } else {
        ESP_LOGI(OT_EXT_CLI_TAG, "TCP client iperf stop");
    }
    quit_iperf_group(iperf_parameters->order);
    free(iperf_parameters);
    vTaskDelete(NULL);
}

static void ot_tcp_server_iperf_task(void *pvParameters)
{
    esp_err_t ret = ESP_OK;
    int err = 0;
    OT_IPERF_PARA *iperf_parameters = (OT_IPERF_PARA *)pvParameters;
    struct sockaddr_in6 listen_addr = {0};
    int listen_sock = -1;
    int connect_sock = -1;

    iperf_parameters->order = join_iperf_group(iperf_parameters);
    ESP_GOTO_ON_FALSE((iperf_parameters->order >= 0), ESP_FAIL, exit, OT_EXT_CLI_TAG, "Too many iperf members");

    inet6_aton("::", &listen_addr.sin6_addr);
    listen_addr.sin6_family = AF_INET6;
    listen_addr.sin6_port = htons(iperf_parameters->local_port);

    listen_sock = socket(AF_INET6, SOCK_STREAM, IPPROTO_IPV6);
    ESP_GOTO_ON_FALSE((listen_sock >= 0), ESP_FAIL, exit, OT_EXT_CLI_TAG, "Unable to create socket: errno %d", errno);
    ESP_LOGI(OT_EXT_CLI_TAG, "Socket created");

    err = bind(listen_sock, (struct sockaddr *)&listen_addr, sizeof(struct sockaddr_in6));
    ESP_GOTO_ON_FALSE((err == 0), ESP_FAIL, exit, OT_EXT_CLI_TAG, "Socket unable to bind: errno %d, IPPROTO: %d", errno, AF_INET6);
    ESP_LOGI(OT_EXT_CLI_TAG, "Socket bound, port %d", iperf_parameters->local_port);

    err = listen(listen_sock, 1);
    ESP_GOTO_ON_FALSE((err == 0), ESP_FAIL, exit, OT_EXT_CLI_TAG, "Error occurred during listen: errno %d", errno);
    ESP_LOGI(OT_EXT_CLI_TAG, "Socket listening");

    struct sockaddr_storage source_addr;
    socklen_t addr_len = sizeof(source_addr);
    struct timeval timeout = {0};
    timeout.tv_sec = IPERF_SOCKET_RX_TIMEOUT;
    setsockopt(listen_sock, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
    connect_sock = accept(listen_sock, (struct sockaddr *)&source_addr, &addr_len);
    ESP_GOTO_ON_FALSE((connect_sock >= 0), ESP_FAIL, exit, OT_EXT_CLI_TAG, "The TCP server is unable to accept: errno %d", errno);
    inet6_ntoa_r(((struct sockaddr_in6 *)&source_addr)->sin6_addr, iperf_parameters->remote_ipaddr,
                 sizeof(iperf_parameters->remote_ipaddr));
    ESP_LOGI(OT_EXT_CLI_TAG, "Socket accepted ip address: %s", iperf_parameters->remote_ipaddr);

    uint32_t want_len = iperf_parameters->length;
    char *recv_buffer = malloc(want_len);
    ESP_GOTO_ON_FALSE((recv_buffer != NULL), ESP_FAIL, exit, OT_EXT_CLI_TAG, "Not enough memory");

    if (pdPASS != xTaskCreate(ot_iperf_report_task, "ot_iperf_report", 4096, iperf_parameters, 4, NULL)) {
        err = -1;
    }
    ESP_GOTO_ON_FALSE((err != -1), ESP_FAIL, exit, OT_EXT_CLI_TAG, "ot TCP server iperf report task not create");

    xSemaphoreTake(Xsemaphore_iperf[iperf_parameters->order], portMAX_DELAY);
    iperf_parameters->run = 1;
    xSemaphoreGive(Xsemaphore_iperf[iperf_parameters->order]);
    setsockopt(connect_sock, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
    while (iperf_parameters->run) {
        int32_t len = recv(connect_sock, recv_buffer, want_len, 0);
        if (len > 0) {
            xSemaphoreTake(Xsemaphore_iperf[iperf_parameters->order], portMAX_DELAY);
            iperf_parameters->data_nums += len;
            xSemaphoreGive(Xsemaphore_iperf[iperf_parameters->order]);
        }
    }
    free(recv_buffer);

exit:
    if (listen_sock >= 0) {
        shutdown(listen_sock, 0);
        close(listen_sock);
    }
    if (connect_sock >= 0) {
        shutdown(connect_sock, 0);
        close(connect_sock);
    }
    if (ret != ESP_OK) {
        ESP_LOGE(OT_EXT_CLI_TAG, "Fail to create ot TCP server iperf");
    } else {
        ESP_LOGI(OT_EXT_CLI_TAG, "TCP server iperf stop");
    }
    quit_iperf_group(iperf_parameters->order);
    free(iperf_parameters);
    vTaskDelete(NULL);
}

static void ot_udp_client_iperf_task(void *pvParameters)
{
    esp_err_t ret = ESP_OK;
    int err = 0;
    int sock_created = 0;
    OT_IPERF_PARA *iperf_parameters = (OT_IPERF_PARA *)pvParameters;
    struct sockaddr_in6 dest_addr = {0};
    int sock = -1;

    iperf_parameters->order = join_iperf_group(iperf_parameters);
    ESP_GOTO_ON_FALSE((iperf_parameters->order >= 0), ESP_FAIL, exit, OT_EXT_CLI_TAG, "Too many iperf members");

    sock = socket(AF_INET6, SOCK_DGRAM, IPPROTO_IPV6);
    ESP_GOTO_ON_FALSE((sock >= 0), ESP_FAIL, exit, OT_EXT_CLI_TAG, "Unable to create socket: errno %d", errno);
    ESP_LOGI(OT_EXT_CLI_TAG, "Socket created");
    sock_created = 1;

    inet6_aton(iperf_parameters->remote_ipaddr, &dest_addr.sin6_addr);
    dest_addr.sin6_family = AF_INET6;
    dest_addr.sin6_port = htons(iperf_parameters->remote_port);
    ESP_LOGI(OT_EXT_CLI_TAG, "Sending to %s : %d", iperf_parameters->remote_ipaddr, iperf_parameters->remote_port);

    uint32_t want_len = iperf_parameters->length;
    char *send_buffer = malloc(want_len);
    ESP_GOTO_ON_FALSE((send_buffer != NULL), ESP_FAIL, exit, OT_EXT_CLI_TAG, "Not enough memory");

    if (pdPASS != xTaskCreate(ot_iperf_report_task, "ot_iperf_report", 4096, iperf_parameters, 4, NULL)) {
        err = -1;
    }
    ESP_GOTO_ON_FALSE((err != -1), ESP_FAIL, exit, OT_EXT_CLI_TAG, "ot UDP client iperf report task not create");

    xSemaphoreTake(Xsemaphore_iperf[iperf_parameters->order], portMAX_DELAY);
    iperf_parameters->run = 1;
    xSemaphoreGive(Xsemaphore_iperf[iperf_parameters->order]);
    while (iperf_parameters->run) {
        int32_t len = sendto(sock, send_buffer, want_len, 0, (struct sockaddr *)&dest_addr, sizeof(dest_addr));
        if (len > 0) {
            xSemaphoreTake(Xsemaphore_iperf[iperf_parameters->order], portMAX_DELAY);
            iperf_parameters->data_nums += len;
            xSemaphoreGive(Xsemaphore_iperf[iperf_parameters->order]);
        }
    }
    free(send_buffer);

exit:
    if (sock_created) {
        shutdown(sock, 0);
        close(sock);
    }
    if (ret != ESP_OK) {
        ESP_LOGE(OT_EXT_CLI_TAG, "Fail to create ot UDP client iperf");
    } else {
        ESP_LOGI(OT_EXT_CLI_TAG, "UDP client iperf stop");
    }
    quit_iperf_group(iperf_parameters->order);
    free(iperf_parameters);
    vTaskDelete(NULL);
}

static void ot_udp_server_iperf_task(void *pvParameters)
{
    esp_err_t ret = ESP_OK;
    int err = 0;
    OT_IPERF_PARA *iperf_parameters = (OT_IPERF_PARA *)pvParameters;
    struct sockaddr_in6 listen_addr = {0};
    struct sockaddr_storage source_addr;
    socklen_t socklen = sizeof(source_addr);
    int sock = -1;
    int task_created = 0;

    iperf_parameters->order = join_iperf_group(iperf_parameters);
    ESP_GOTO_ON_FALSE((iperf_parameters->order >= 0), ESP_FAIL, exit, OT_EXT_CLI_TAG, "Too many iperf members");

    inet6_aton("::", &listen_addr.sin6_addr);
    listen_addr.sin6_family = AF_INET6;
    listen_addr.sin6_port = htons(iperf_parameters->local_port);

    sock = socket(AF_INET6, SOCK_DGRAM, IPPROTO_IPV6);
    ESP_GOTO_ON_FALSE((sock >= 0), ESP_FAIL, exit, OT_EXT_CLI_TAG, "Unable to create socket: errno %d", errno);
    ESP_LOGI(OT_EXT_CLI_TAG, "Socket created");

    err = bind(sock, (struct sockaddr *)&listen_addr, sizeof(struct sockaddr_in6));
    ESP_GOTO_ON_FALSE((err == 0), ESP_FAIL, exit, OT_EXT_CLI_TAG, "Socket unable to bind: errno %d, IPPROTO: %d", errno, AF_INET6);
    ESP_LOGI(OT_EXT_CLI_TAG, "Socket bound, port %d", iperf_parameters->local_port);

    uint32_t want_len = iperf_parameters->length;
    char *recv_buffer = malloc(want_len);
    ESP_GOTO_ON_FALSE((recv_buffer != NULL), ESP_FAIL, exit, OT_EXT_CLI_TAG, "Not enough memory");

    struct timeval timeout = {0};
    timeout.tv_sec = IPERF_SOCKET_RX_TIMEOUT;
    xSemaphoreTake(Xsemaphore_iperf[iperf_parameters->order], portMAX_DELAY);
    iperf_parameters->run = 1;
    xSemaphoreGive(Xsemaphore_iperf[iperf_parameters->order]);
    setsockopt(sock, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout));
    while (iperf_parameters->run) {
        int32_t len = recvfrom(sock, recv_buffer, want_len, 0, (struct sockaddr *)&source_addr, &socklen);
        if (!task_created) {
            task_created = 1;
            if (errno != EWOULDBLOCK) {
                if (pdPASS != xTaskCreate(ot_iperf_report_task, "ot_iperf_report", 4096, iperf_parameters, 6, NULL)) {
                    err = -1;
                }
                ESP_GOTO_ON_FALSE((err != -1), ESP_FAIL, exit, OT_EXT_CLI_TAG, "ot UDP server iperf report task not create");
            } else {
                ESP_LOGE(OT_EXT_CLI_TAG, "UDP server iperf timeout");
                iperf_parameters->run = 0;
            }
        }
        if (len > 0) {
            xSemaphoreTake(Xsemaphore_iperf[iperf_parameters->order], portMAX_DELAY);
            iperf_parameters->data_nums += len;
            xSemaphoreGive(Xsemaphore_iperf[iperf_parameters->order]);
        }
    }
    free(recv_buffer);

exit:
    if (sock >= 0) {
        shutdown(sock, 0);
        close(sock);
    }
    if (ret != ESP_OK) {
        ESP_LOGE(OT_EXT_CLI_TAG, "Fail to create ot UDP server iperf");
    } else {
        ESP_LOGI(OT_EXT_CLI_TAG, "UDP server iperf stop");
    }
    quit_iperf_group(iperf_parameters->order);
    free(iperf_parameters);
    vTaskDelete(NULL);
}

OT_IPERF_PARA *iperf_parameters_init(iperf_cfg_t *cfg)
{
    OT_IPERF_PARA *iperf_parameters = malloc(sizeof(OT_IPERF_PARA));
    iperf_parameters->run = 0;
    iperf_parameters->stop = 0;
    iperf_parameters->interval = cfg->interval;
    iperf_parameters->time = cfg->time;
    iperf_parameters->local_port = cfg->sport;
    iperf_parameters->remote_port = cfg->dport;
    iperf_parameters->data_nums = 0;
    if ((cfg->flag & IPERF_FLAG_CLIENT) != 0) {
        strcpy(iperf_parameters->remote_ipaddr, cfg->destination_ip6);
        iperf_parameters->length = cfg->len_send_buf;
    } else {
        strcpy(iperf_parameters->remote_ipaddr, "::");
        iperf_parameters->length = IPERF_TCP_RX_LEN;
    }

    return iperf_parameters;
}

void ot_iperf_start(iperf_cfg_t *cfg)
{
    static int ot_iperf_init_flag = 1;
    if (ot_iperf_init_flag) {
        ot_iperf_init_flag = 0;
        Xsemaphore_iperf_join = xSemaphoreCreateMutex();
        for (int i = 0; i < OT_IPERF_MAX_NUMS; i++) {
            Xsemaphore_iperf[i] = xSemaphoreCreateMutex();
            iperf_group[i] = 0;
            iperf_run[i] = NULL;
        }
    }

    OT_IPERF_PARA *iperf_parameters = iperf_parameters_init(cfg);

    uint32_t flag = cfg->flag;
    if ((flag & IPERF_FLAG_TCP) != 0) {
        if ((flag & IPERF_FLAG_CLIENT) != 0) {
            if (pdPASS !=
                xTaskCreate(ot_tcp_client_iperf_task, "ot_tcp_client_iperf", 4096, iperf_parameters, 4, NULL)) {
                ESP_LOGI(OT_EXT_CLI_TAG, "ot TCP client iperf task not create");
                return;
            }
        } else {
            if (pdPASS !=
                xTaskCreate(ot_tcp_server_iperf_task, "ot_tcp_server_iperf", 4096, iperf_parameters, 4, NULL)) {
                ESP_LOGI(OT_EXT_CLI_TAG, "ot TCP server iperf task not create");
                return;
            }
        }
    } else {
        if ((flag & IPERF_FLAG_CLIENT) != 0) {
            if (pdPASS !=
                xTaskCreate(ot_udp_client_iperf_task, "ot_udp_client_iperf", 4096, iperf_parameters, 4, NULL)) {
                ESP_LOGI(OT_EXT_CLI_TAG, "ot UDP client iperf task not create");
                return;
            }
        } else {
            if (pdPASS !=
                xTaskCreate(ot_udp_server_iperf_task, "ot_udp_server_iperf", 4096, iperf_parameters, 4, NULL)) {
                ESP_LOGI(OT_EXT_CLI_TAG, "ot UDP server iperf task not create");
                return;
            }
        }
    }
}

void ot_iperf_stop()
{
    xSemaphoreTake(Xsemaphore_iperf_join, portMAX_DELAY);
    for (int i = 0; i < OT_IPERF_MAX_NUMS; i++) {
        if (iperf_group[i] == 1 && iperf_run[i] != NULL) {
            xSemaphoreTake(Xsemaphore_iperf[i], portMAX_DELAY);
            iperf_run[i]->stop = 1;
            xSemaphoreGive(Xsemaphore_iperf[i]);
        }
    }
    xSemaphoreGive(Xsemaphore_iperf_join);
}

otError esp_ot_process_iperf(void *aContext, uint8_t aArgsLength, char *aArgs[])
{
    (void)(aContext);
    (void)(aArgsLength);
    iperf_cfg_t cfg;
    memset(&cfg, 0, sizeof(cfg));
    int client_flag = 0;
    // set iperf default flag: tcp server
    IPERF_FLAG_SET(cfg.flag, IPERF_FLAG_TCP);
    IPERF_FLAG_SET(cfg.flag, IPERF_FLAG_SERVER);
    cfg.time = IPERF_DEFAULT_TIME;
    cfg.type = IPERF_IP_TYPE_IPV4;
    cfg.len_send_buf = OT_IPERF_DEFAULT_LEN;
    cfg.format = KBITS_PER_SEC;
    int ot_iperf = 0;
    if (aArgsLength == 0) {
        otCliOutputFormat("---iperf parameter---\n");
        otCliOutputFormat("-V                  :     use IPV6 address\n");
        otCliOutputFormat("-s                  :     server mode, only receive\n");
        otCliOutputFormat("-u                  :     upd mode\n");
        otCliOutputFormat("-c <addr>           :     client mode, only transmit\n");
        otCliOutputFormat("-i <interval>       :     seconds between periodic bandwidth reports\n");
        otCliOutputFormat("-t <time>           :     time in seconds to transmit for (default 30 secs)\n");
        otCliOutputFormat("-p <port>           :     server port to listen on/connect to\n");
        otCliOutputFormat("-l <len_send_buf>   :     the lenth of send buffer\n");
        otCliOutputFormat("-f <output_format>  :     the output format of the report (Mbit/sec, Kbit/sec, bit/sec; "
                          "default Mbit/sec)\n");
        otCliOutputFormat("-ot                 :     users can create multi iperf tasks with -ot\n");
        otCliOutputFormat("---example---\n");
        otCliOutputFormat("create a tcp server :     iperf -V -s -i 3 -p 5001 -t 60 -f M\n");
        otCliOutputFormat("create a udp client :     iperf -V -c <addr> -u -i 3 -t 60 -p 5001 -l 512 -f B\n");
    } else {
        for (int i = 0; i < aArgsLength; i++) {
            if (strcmp(aArgs[i], "-c") == 0) {
                IPERF_FLAG_SET(cfg.flag, IPERF_FLAG_CLIENT);
                IPERF_FLAG_CLR(cfg.flag, IPERF_FLAG_SERVER);
                i++;
                strcpy(s_dest_ip_addr, aArgs[i]);
                client_flag = 1;
            } else if (strcmp(aArgs[i], "-s") == 0) {
                IPERF_FLAG_SET(cfg.flag, IPERF_FLAG_SERVER);
                IPERF_FLAG_CLR(cfg.flag, IPERF_FLAG_CLIENT);
            } else if (strcmp(aArgs[i], "-V") == 0) {
                cfg.type = IPERF_IP_TYPE_IPV6;
            } else if (strcmp(aArgs[i], "-u") == 0) {
                IPERF_FLAG_SET(cfg.flag, IPERF_FLAG_UDP);
                IPERF_FLAG_CLR(cfg.flag, IPERF_FLAG_TCP);
            } else if (strcmp(aArgs[i], "-p") == 0) {
                i++;
                if (cfg.flag & IPERF_FLAG_SERVER) {
                    cfg.sport = atoi(aArgs[i]);
                    cfg.dport = IPERF_DEFAULT_PORT;
                } else {
                    cfg.sport = IPERF_DEFAULT_PORT;
                    cfg.dport = atoi(aArgs[i]);
                }
                otCliOutputFormat("dp:%d\n", cfg.dport);
                otCliOutputFormat("sp:%d\n", cfg.sport);
            } else if (strcmp(aArgs[i], "-i") == 0) {
                i++;
                if (atoi(aArgs[i]) < 0) {
                    cfg.interval = IPERF_DEFAULT_INTERVAL;
                } else {
                    cfg.interval = atoi(aArgs[i]);
                }
                otCliOutputFormat("i:%d\n", cfg.interval);
            } else if (strcmp(aArgs[i], "-t") == 0) {
                i++;
                cfg.time = atoi(aArgs[i]);
                if (cfg.time <= cfg.interval) {
                    cfg.time = cfg.interval;
                }
                otCliOutputFormat("t:%d\n", cfg.time);
            } else if (strcmp(aArgs[i], "-l") == 0) {
                i++;
                if (atoi(aArgs[i]) <= 0) {
                    ESP_LOGE(OT_EXT_CLI_TAG, "Invalid arguments.");
                } else {
                    cfg.len_send_buf = atoi(aArgs[i]);
                }
            } else if (strcmp(aArgs[i], "-a") == 0) {
                iperf_stop();
                ot_iperf_stop();
                return OT_ERROR_NONE;
            } else if (strcmp(aArgs[i], "-f") == 0) {
                i++;
                const char *unit[3] = {"M", "K", "B"};
                if (i >= aArgsLength) {
                    return OT_ERROR_INVALID_ARGS;
                } else {
                    for (uint8_t idx = 0; idx <= 3; idx++) {
                        if (idx == 3) {
                            return OT_ERROR_INVALID_ARGS;
                        }
                        if (strcmp(aArgs[i], unit[idx]) == 0) {
                            cfg.format = idx;
                            break;
                        }
                    }
                }
                otCliOutputFormat("f:%sbit/s\n", strcmp(unit[cfg.format], "B") == 0 ? "\0" : unit[cfg.format]);
            } else if (strcmp(aArgs[i], "-ot") == 0) {
                ot_iperf = 1;
            }
        }
        if (client_flag) {
            if (cfg.type == IPERF_IP_TYPE_IPV4) {
                cfg.destination_ip4 = inet_addr(s_dest_ip_addr);
                char ip_addr[50];
                strncpy(ip_addr, inet_ntoa(cfg.destination_ip4), sizeof(ip_addr));
                otCliOutputFormat("ip:%s\n", ip_addr);
            } else {
                cfg.destination_ip6 = s_dest_ip_addr;
                otCliOutputFormat("ip:%s\n", cfg.destination_ip6);
            }
        }
        if (ot_iperf == 1) {
            ot_iperf_start(&cfg);
        } else {
            iperf_start(&cfg);
        }
    }
    return OT_ERROR_NONE;
}
