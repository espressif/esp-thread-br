#ifndef _OT_LIBRARY_H_
#define _OT_LIBRARY_H_
#include "stdio.h"
#include "stdint.h"
#include "string.h"

#include "cJSON.h"
#include "esp_err.h"

#define JSON_BUFF_SIZE 512      /*分配给JSON字符串的大小*/
#define JSON_TYPE 1             /*定义将结构体转换为JSON类型*/

/*---------------------------------------------
        Thread netWork Status
-----------------------------------------------*/
typedef struct status_ipv6 {
    char* linkLocalAddress;
    char* localAddress;
    char* meshLocalAddress;
    char* meshLocalPrefix;
}sta_ipv6_t;
cJSON* struct_sta_ipv6_json(void* s_ipv6);
sta_ipv6_t json_sta_ipv6_strcut(cJSON* j_ipv6);

typedef struct status_network {
    char* name;
    char* PANID;
    char* PartitionID;
    char* XPANID;
}sta_network_t;
cJSON* struct_sta_network_json(void* s_network);
sta_network_t json_sta_network_strcut(cJSON* j_network);

typedef struct status_openthread_info {
    char* version;
    char* version_api;
    char *PSKc;
}sta_ot_info_t;
cJSON* struct_sta_ot_info_json(void* s_info);
sta_ot_info_t json_sta_ot_info_strcut(cJSON* j_info);

typedef struct status_openthread_rcp {
    char* channel;
    char* state;
    char* EUI64;
    char* txPower;
    char* version;
}sta_ot_rcp_t;
cJSON* struct_sta_ot_rcp_json(void* s_rcp);
sta_ot_rcp_t json_sta_ot_rcp_strcut(cJSON* j_rcp);

typedef struct status_WPAN {
    char* service;
}sta_WPAN_t;
cJSON* struct_sta_WPAN_json(void* s_wpan);
sta_WPAN_t json_sta_WPAN_strcut(cJSON* j_wpan);

typedef struct openthread_status {
    sta_ipv6_t* ipv6;
    sta_network_t* network;
    sta_ot_info_t* ot_info;
    sta_ot_rcp_t* ot_rcp;
    sta_WPAN_t* wpan;
}ot_status_t;

esp_err_t init_default_ot_status(ot_status_t* thread_status);

cJSON * ot_status_struct_convert2_json(ot_status_t *status);
ot_status_t *ot_status_json_convert2_struct(cJSON* root);

void free_ot_status(ot_status_t* status);

/*---------------------------------------------
        Scan Thread netWork
-----------------------------------------------*/
typedef struct thread_network_information {
    char* id;
    char* network_name;
    char* extended_PANID;
    char* PANID;
    char* extAddress;
    char* channel;
    char* Rssi;
    char* LQI;

}thread_avai_network_t;

typedef struct thread_networks_node
{
    thread_avai_network_t *network;
    struct thread_networks_node *next;
}network_list_t;

cJSON * avai_network_struct_convert2_json(thread_avai_network_t *network);
thread_avai_network_t *avai_network_json_convert2_struct(cJSON* root);

esp_err_t init_avai_thread_networks_list(network_list_t* list);
esp_err_t append_avai_thread_networks_list(network_list_t* list, thread_avai_network_t network);
void destroy_avai_thread_networks_list(network_list_t* list);
void free_avai_network(thread_avai_network_t *network);

#endif