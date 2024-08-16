/*
 * SPDX-FileCopyrightText: 2021-2022 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "esp_ot_iperf.h"
#include "esp_check.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_ot_cli_extension.h"
#include "iperf.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "lwip/inet.h"
#include "openthread/cli.h"

static char s_dest_ip_addr[50];
static char s_src_ip_addr[50];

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
    cfg.source.type = ESP_IPADDR_TYPE_V4;
    cfg.destination.type = ESP_IPADDR_TYPE_V4;
    cfg.len_send_buf = OT_IPERF_DEFAULT_LEN;
    cfg.format = KBITS_PER_SEC;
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
                cfg.source.type = ESP_IPADDR_TYPE_V6;
                cfg.destination.type = ESP_IPADDR_TYPE_V6;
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
                return OT_ERROR_NONE;
            } else if (strcmp(aArgs[i], "-f") == 0) {
                i++;
                const char *unit[3] = {"m", "k", "b"};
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
            } else if (strcmp(aArgs[i], "-b") == 0) {
                i++;
                const char unit[3] = {'M', 'K', 'B'};
                const int coefficient[3] = {1000000, 1000, 1};
                int len = strlen(aArgs[i]);
                int bandwidth = 0;
                char real_unit = aArgs[i][len - 1];
                if (i >= aArgsLength || len < 2) {
                    return OT_ERROR_INVALID_ARGS;
                } else {
                    for (uint8_t idx = 0; idx <= 3; idx++) {
                        if (idx == 3) {
                            return OT_ERROR_INVALID_ARGS;
                        }
                        if (real_unit == unit[idx]) {
                            char bandwidth_str[32];
                            memcpy(bandwidth_str, aArgs[i], len - 1);
                            bandwidth_str[len - 1] = '\0';
                            bandwidth = atoi(bandwidth_str);
                            if (bandwidth == 0) {
                                return OT_ERROR_INVALID_ARGS;
                            }
                            otCliOutputFormat("b:%d%cbit/s\n", bandwidth, real_unit);
                            bandwidth *= coefficient[idx];
                            cfg.bw_lim = bandwidth;
                            break;
                        }
                    }
                }
            }
        }
        if (client_flag) {
            if (cfg.destination.type == ESP_IPADDR_TYPE_V4) {
                if (esp_netif_str_to_ip4(s_dest_ip_addr, &cfg.destination.u_addr.ip4) != ESP_OK) {
                    ESP_LOGE(OT_EXT_CLI_TAG, "Failed to convert");
                    return OT_ERROR_NONE;
                }
                if (esp_netif_str_to_ip4(s_src_ip_addr, &cfg.destination.u_addr.ip4) != ESP_OK) {
                    ESP_LOGE(OT_EXT_CLI_TAG, "Failed to convert");
                    return OT_ERROR_NONE;
                }
            } else {
                if (esp_netif_str_to_ip6(s_dest_ip_addr, &cfg.destination.u_addr.ip6) != ESP_OK) {
                    ESP_LOGE(OT_EXT_CLI_TAG, "Failed to convert");
                    return OT_ERROR_NONE;
                }
            }
        }
        iperf_start_instance(&cfg);
    }
    return OT_ERROR_NONE;
}
