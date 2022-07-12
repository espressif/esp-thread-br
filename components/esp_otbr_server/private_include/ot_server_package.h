#pragma once

#include "ot_server_library.h"

// define the version of ot_server_package
#define OT_SERVER_PACKAGE_VERSION_NUMBER "v1.0.0"
#define OT_SERVER_PACKAGE_VERSION_MAX_SIZE 10
// a data package for swap data between server and client.
typedef struct data_package {
    char version[OT_SERVER_PACKAGE_VERSION_MAX_SIZE];
    char *content;
} data_package_t;

esp_err_t init_ot_server_package(openthread_status_t *status, thread_network_list_t *list);
void free_ot_server_package(openthread_status_t *thread_status, thread_network_list_t *list);
esp_err_t verify_ot_server_package(cJSON *root);

cJSON *encode_thread_status_package(void);
esp_err_t decode_thread_status_package(data_package_t *arg);

cJSON *encode_available_thread_networks_package(void);
esp_err_t decode_available_thread_networks_package(data_package_t *arg);

cJSON *form_openthread_network(cJSON *content);
cJSON *thread_network_add_on_mesh_prefix(cJSON *content);
cJSON *thread_network_delete_on_mesh_prefix(cJSON *content);

cJSON *encode_thread_networks_topology_package(void);