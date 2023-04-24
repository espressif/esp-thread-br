/*
 * SPDX-FileCopyrightText: 2022 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "openthread/error.h"
#ifdef __cplusplus
extern "C" {
#endif

#include "esp_br_web_library.h"

#define ERROR_EXIT(x, goto_tag, log_tag, format, ...)                                    \
    do {                                                                                 \
        otError err_rc_ = (otError)(x);                                                  \
        if (unlikely(err_rc_ != OT_ERROR_NONE)) {                                        \
            ESP_LOGE(log_tag, "%s(%d): " format, __FUNCTION__, __LINE__, ##__VA_ARGS__); \
            ret = err_rc_;                                                               \
            goto goto_tag;                                                               \
        }                                                                                \
    } while (0)

#define FALSE_RETURN(a, err_code, log_tag, format, ...)                                   \
    do {                                                                                  \
        if (unlikely(!(a))) {                                                             \
            ESP_LOGE(log_tag, "%s(%d): " format, __FUNCTION__, __LINE__, ##__VA_ARGS__);  \
            cJSON *root = cJSON_CreateObject();                                           \
            cJSON_AddItemToObject(root, "error", cJSON_CreateNumber((uint32_t)err_code)); \
            cJSON_AddItemToObject(root, "result", cJSON_CreateString("failed"));          \
            cJSON_AddItemToObject(root, "message", cJSON_CreateString(format));           \
            return root;                                                                  \
        }                                                                                 \
    } while (0)

cJSON *respond_package(cJSON *error, cJSON *result, cJSON *message);
cJSON *obtain_thread_network_information(void);
cJSON *scan_available_openthread_networks(void);
cJSON *form_openthread_network(const thread_network_form_param_t *param);
cJSON *join_openthread_network(const thread_network_join_param_t *param);
cJSON *add_openthread_network_prefix(cJSON *root);
cJSON *delete_openthread_network_prefix(cJSON *root);
cJSON *openthread_network_commissioner(cJSON *root);
cJSON *get_current_thread_node_information(void);
cJSON *get_thread_network_tolplogy(void);
#ifdef __cplusplus
}
#endif
