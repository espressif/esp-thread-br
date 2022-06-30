#pragma once

#include "ot_server_library.h"

// define the version of ot_server_package
#define TW_AGREEMENT_VERSION "v1.0.0"

// define number of server function
typedef enum
{
    TW_Scan,
    TW_Status,
    TW_Search,
    TW_Form,
    TW_Settings,
    TW_Topology
}content_function_t;

// define tw_agrement struct
typedef struct data_package
{
    char version[7];
    char *content;

}data_package_t;  

esp_err_t init_ot_server_package(openthread_status_t *status,thread_network_list_t* list);
void free_ot_server_package(openthread_status_t* thread_status,thread_network_list_t* list);

cJSON * encode_thread_status_package(void);
esp_err_t decode_thread_status_package(data_package_t *arg);

cJSON * encode_avai_thread_networks_package(void);
esp_err_t decode_avai_thread_networks_package(data_package_t *arg);
