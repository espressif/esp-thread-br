/*
 * SPDX-FileCopyrightText: 2022 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "esp_br_web_library.h"
#include "cJSON.h"
#include "esp_check.h"
#include "esp_err.h"
#include "esp_log.h"
#include "malloc.h"
#include "stdint.h"
#include "stdio.h"
#include "stdlib.h"
#include "string.h"
#include <stdlib.h>
#include "openthread/dataset.h"
#include "openthread/error.h"

#define LIBRARY_TAG "web_library"

// convert variable name to string
#define VARIABLE_NAME(name) (#name)
/*---------------------------------------------------------------------------------
                                usual method
---------------------------------------------------------------------------------*/
/**
 * @brief The function is to convert bytes to hex's string
 * @param[in]   hex is an array of bytes which will be converted to string.
 * @param[out]  str is an array to record the @p hex's string type whose size is @param bytes *2.
 * @param[in]   size is the bytes number of @p hex.
 * @return
 *          -   ESP_OK: Convert hex to string successfully.
 *          -   ESP_FAIL: @p hex is null.
 */
esp_err_t hex_to_string(uint8_t hex[], char str[], size_t size)
{
    if (hex == NULL)
        return ESP_FAIL;
    for (int i = 0, j = 0; i < size * 2; i += 2, j++) {
        str[i] = (hex[j] & (0xf0)) >> 4;
        if (str[i] <= 9)
            str[i] = str[i] + '0';
        else
            str[i] = str[i] - 10 + 'a';

        str[i + 1] = (hex[j] & (0x0f));
        if (str[i + 1] <= 9)
            str[i + 1] = str[i + 1] + '0';
        else
            str[i + 1] = str[i + 1] - 10 + 'a';
    }
    str[size * 2] = '\0';
    return ESP_OK;
}

/**
 * @brief The function is to convert hex's string to bytes
 *
 * @param[out]  str is string which will be converted to bytes.
 * @param[in]   hex is an array to record the byte type of @p str
 * @param[in]   size is the length of @p str.
 * @return
 *          -   ESP_OK: convert string to hex successfully.
 *          -   ESP_FAIL: @p str is null or the size of @p str is mismatch.
 */
esp_err_t string_to_hex(char str[], uint8_t hex[], size_t size)
{
    if (!str || strlen(str) != size * 2)
        return ESP_FAIL;
    for (int i = 0, j = 0; j < size; i += 2, j++) {
        hex[j] = 0;
        if (str[i] >= '0' && str[i] <= '9')
            hex[j] = (str[i] - '0') << 4;
        else if (str[i] >= 'a' && str[i] <= 'f')
            hex[j] = (str[i] - 'a' + 10) << 4;
        else if (str[i] >= 'A' && str[i] <= 'F')
            hex[j] = (str[i] - 'A' + 10) << 4;
        else
            return ESP_FAIL;

        if (str[i + 1] >= '0' && str[i + 1] <= '9')
            hex[j] = (hex[j] & 0xf0) | ((str[i + 1] - '0') & 0x0f);
        else if (str[i + 1] >= 'a' && str[i + 1] <= 'f')
            hex[j] = (hex[j] & 0xf0) | ((str[i + 1] + 10 - '0') & 0x0f);
        else if (str[i + 1] >= 'A' && str[i + 1] <= 'F')
            hex[j] = (hex[j] & 0xf0) | ((str[i + 1] + 10 - 'A') & 0x0f);
        else
            return ESP_FAIL;
    }
    return ESP_OK;
}

/*---------------------------------------------------------------------------------
                               thread_status
---------------------------------------------------------------------------------*/
#define CREATE_JSON_CHILD_TIEM(child_json, to_json, from_struct, type, element) \
    cJSON *child_json = cJSON_CreateObject();                                   \
    if (child_json)                                                             \
        cJSON_AddItemToObject(to_json, #element, child_json);

/**
 * @brief The function is to convert the struct of openthread status to json type
 *
 * @param[in] status is the pointer points to the address of a status's instance
 * @return The cJSON type of openthread status.
 */

cJSON *ot_status_struct_convert2_json(openthread_status_t *status)
{
    cJSON *root = cJSON_CreateObject();

    char address[OT_IP6_ADDRESS_STRING_SIZE];
    char prefix[OT_IP6_PREFIX_STRING_SIZE];
    otIp6AddressToString((const otIp6Address *)&status->ipv6.link_local_address, address, OT_IP6_ADDRESS_STRING_SIZE);
    cJSON_AddStringToObject(root, "IPv6:LinkLocalAddress", address);

    otIp6AddressToString((const otIp6Address *)&status->ipv6.routing_local_address, address,
                         OT_IP6_ADDRESS_STRING_SIZE);
    cJSON_AddStringToObject(root, "IPv6:RoutingLocalAddress", address);

    otIp6AddressToString((const otIp6Address *)&status->ipv6.mesh_local_address, address, OT_IP6_ADDRESS_STRING_SIZE);
    cJSON_AddStringToObject(root, "IPv6:MeshLocalAddress", address);

    otIp6PrefixToString((const otIp6Prefix *)&status->ipv6.mesh_local_prefix, prefix, OT_IP6_PREFIX_STRING_SIZE);
    cJSON_AddStringToObject(root, "IPv6:MeshLocalPrefix", prefix);

    char format[64];
    sprintf(format, "%s", status->network.name.m8);
    cJSON_AddStringToObject(root, "Network:Name", format);
    sprintf(format, "0x%x", status->network.panid);
    cJSON_AddStringToObject(root, "Network:PANID", format);
    sprintf(format, "%lu", status->network.partition_id);
    cJSON_AddStringToObject(root, "Network:PartitionID", format);
    otIp6PrefixToString((const otIp6Prefix *)&status->network.xpanid, prefix, OT_IP6_PREFIX_STRING_SIZE);
    cJSON_AddStringToObject(root, "Network:XPANID", prefix);

    sprintf(format, "%d", status->information.version);
    cJSON_AddStringToObject(root, "OpenThread:Version", format);
    sprintf(format, "%d", status->information.version_api);
    cJSON_AddStringToObject(root, "OpenThread:Version API", format);
    cJSON_AddStringToObject(root, "RCP:Role", otThreadDeviceRoleToString(status->information.role));
    hex_to_string(status->information.PSKc.m8, format, sizeof(otPskc));
    cJSON_AddStringToObject(root, "OpenThread:PSKc", format);

    sprintf(format, "%d", status->rcp.channel);
    cJSON_AddStringToObject(root, "RCP:Channel", format);
    sprintf(format, "%02x:%02x:%02x:%02x:%02x:%02x:%02x:%02x", status->rcp.EUI64.m8[0], status->rcp.EUI64.m8[1],
            status->rcp.EUI64.m8[2], status->rcp.EUI64.m8[3], status->rcp.EUI64.m8[4], status->rcp.EUI64.m8[5],
            status->rcp.EUI64.m8[6], status->rcp.EUI64.m8[7]);
    cJSON_AddStringToObject(root, "RCP:EUI64", format);
    sprintf(format, "%d", status->rcp.txpower);
    cJSON_AddStringToObject(root, "RCP:TxPower", format);
    cJSON_AddStringToObject(root, "RCP:Version", status->rcp.version);

    cJSON_AddStringToObject(root, "WPAN service", status->wpan.service);

    return root;
}

/**
 * @brief The function is to convert the json type of openthread status to struct.
 *
 * @param[in] root is the json type of openthread status
 * @return a struct of @param root.
 * @note the return value is created by malloc, which MUST be free after use.
 */
openthread_status_t *ot_status_json_convert2_struct(cJSON *root)
{
    openthread_status_t *status = NULL;

    return status;
}

/**
 * @brief The functio is to free the memory of thread status object pointer.
 *
 * @param thread_status is a pointer of ot_status_t
 */
void free_ot_status(openthread_status_t *status)
{
}

/*----------------------------------------------------------------------
                       Scan Thread netWork
-----------------------------------------------------------------------*/
/**
 * @brief The function is to convert the struct of openthread availabel network to json type
 *
 * @param[in] network is a pointer points to the address of a availabel network's instance
 * @return thread_avai_network_t struct for @param root
 */
cJSON *network_struct_convert2_json(thread_network_information_t *network)
{
    cJSON *root = cJSON_CreateObject();

    char format[64];
    sprintf(format, "%d", network->id);
    cJSON_AddStringToObject(root, "id", format);
    cJSON_AddStringToObject(root, "nn", network->network_name.m8);

    ESP_RETURN_ON_FALSE(!hex_to_string(network->extended_panid.m8, format, sizeof(network->extended_panid.m8)), root,
                        LIBRARY_TAG, "Failed to convert extended panid");

    cJSON_AddStringToObject(root, "ep", format);

    sprintf(format, "0x%04x", network->panid);
    cJSON_AddStringToObject(root, "pi", format);

    ESP_RETURN_ON_FALSE(!hex_to_string(network->extended_address.m8, format, sizeof(network->extended_address.m8)),
                        root, LIBRARY_TAG, "Failed to convert extended address");

    cJSON_AddStringToObject(root, "ha", format);

    sprintf(format, "%d", network->channel);
    cJSON_AddStringToObject(root, "ch", format);

    sprintf(format, "%d", network->rssi);
    cJSON_AddStringToObject(root, "ri", format);

    sprintf(format, "%d", network->lqi);
    cJSON_AddStringToObject(root, "li", format);

    return root;
}

/**
 * @brief The function is to convert the json type of openthread available network to struct
 *
 * @param[in] root is the json type of openthread available network
 * @return a struct for @param root
 * @note the return value is created by malloc , which MUST free after use.
 */
thread_network_information_t network_json_convert2_struct(cJSON *root)
{
    thread_network_information_t network;

    cJSON *temp = cJSON_GetObjectItem(root, "id");
    if ((temp))
        network.id = temp->valueint;

    if ((temp = cJSON_GetObjectItem(root, "network_name")))
        memcpy(network.network_name.m8, temp->valuestring, strlen(temp->valuestring));

    if (!(temp = cJSON_GetObjectItem(root, "extended_panid"))) {
        ESP_RETURN_ON_FALSE(!string_to_hex(temp->valuestring, network.extended_panid.m8, OT_EXT_PAN_ID_SIZE), network,
                            LIBRARY_TAG, "Failed to convert extended panid");
    }

    if (!(temp = cJSON_GetObjectItem(root, "extended_address"))) {
        ESP_RETURN_ON_FALSE(!string_to_hex(temp->valuestring, network.extended_address.m8, OT_EXT_ADDRESS_SIZE),
                            network, LIBRARY_TAG, "Failed to convert extended address");
    }

    if ((temp = cJSON_GetObjectItem(root, "panid")))
        network.panid = temp->valueint;

    if ((temp = cJSON_GetObjectItem(root, "channel")))
        network.channel = temp->valueint;

    if ((temp = cJSON_GetObjectItem(root, "rssi")))
        network.rssi = temp->valueint;

    if ((temp = cJSON_GetObjectItem(root, "lqi")))
        network.lqi = temp->valueint;

    return network;
}

/**
 * @brief The function is to initalize the list of available thread network.
 *
 * @param[in] list is a pointer represents the head of thead network list, which is required to point to actual address.
 * @return
 *          -   ESP_OK: Initialize network list successfully.
 *          -   ESP_FAIL: Fail to initialize it.
 * @note the pointer of list needs to malloc memeory before this
 */
esp_err_t init_available_thread_networks_list(thread_network_list_t *list)
{
    list->next = NULL;
    list->network = (thread_network_information_t *)malloc(sizeof(thread_network_information_t));
    ESP_RETURN_ON_FALSE(list->network, ESP_FAIL, LIBRARY_TAG, "Failed to create available thread networks list");
    return ESP_OK;
}

/**
 * @brief The function is to append available thread network to networksList.
 *
 * @param[in] list      A pointer of thread network list's head.
 * @param[in] network   A instance of thread_avai_network_t, which will be added to the end of @param list.
 * @return
 *          -   ESP_OK : on success
 *          -   ESP_FAIL : on failure
 */
esp_err_t append_available_thread_networks_list(thread_network_list_t *list, thread_network_information_t network)
{
    ESP_RETURN_ON_FALSE(list, ESP_FAIL, LIBRARY_TAG, "Invalid network list");

    thread_network_list_t *head = list;
    while (head != NULL && head->next != NULL) {
        head = head->next;
    }
    thread_network_list_t *node = (thread_network_list_t *)malloc(sizeof(thread_network_list_t));
    if (node != NULL) {
        node->next = NULL;
        node->network = (thread_network_information_t *)malloc(sizeof(thread_network_information_t));
        if (node->network != NULL)
            memcpy(node->network, &network, sizeof(network)); /* need to free */
        else {
            ESP_LOGW(LIBRARY_TAG, "Failed to create network node");
            return ESP_FAIL;
        }
        head->next = node;
    } else {
        ESP_LOGW(LIBRARY_TAG, "Failed to create network list");
        return ESP_FAIL;
    }

    return ESP_OK;
}

/**
 * @brief The function is to destroy available thread network list.
 *
 * @param[in] list A pointer record the available network list's head.
 */
void destroy_available_thread_networks_list(thread_network_list_t *list)
{
    if (list == NULL)
        return;
    thread_network_list_t *pre = list;
    thread_network_list_t *next = list->next;
    while (next != NULL) {
        free(pre->network);
        free(pre);
        pre = next;
        next = pre->next;
    }
    free(pre->network);
    free(pre); // delete the end node
    return;
}

void free_available_network(thread_network_information_t *network)
{
    free(network);
}

/*----------------------------------------------------------------------
                       Form Thread netWork
-----------------------------------------------------------------------*/
/**
 * @brief The function is to convert to json type of network form parameter to struct.
 *
 * @param[in] content is the cJSON type of network's paramter,
 * @return the struct of thread network form parameter
 */
esp_err_t form_param_json_convert2_struct(cJSON *root, thread_network_form_param_t *param)
{
    esp_err_t ret = ESP_OK;
    param->check = FORM_ERROR_NONE;
    if (!(root)) {
        param->check = FORM_ERROR_TYPE;
        return ESP_FAIL;
    }

    cJSON *temp = cJSON_GetObjectItem(root, "networkName");
    if (!(temp) || strlen(temp->valuestring) > sizeof(otNetworkName)) {
        param->check = FORM_ERROR_NETWORK_NAME;
        return ESP_FAIL;
    } else {
        memcpy(param->network_name.m8, temp->valuestring,
               sizeof(otNetworkName) < strlen(temp->valuestring) + 1 ? sizeof(otNetworkName)
                                                                     : strlen(temp->valuestring) + 1);
    }
    if (!(temp = cJSON_GetObjectItem(root, "channel"))) {
        param->check = FORM_ERROR_NETWORK_CHANNEL;
        return ESP_FAIL;
    }

    param->channel = 0;
    while (*temp->valuestring != '\0') param->channel = param->channel * 10 + *(temp->valuestring++) - '0';
    if (param->channel < 11 || param->channel > 26) {
        param->check = FORM_ERROR_NETWORK_CHANNEL;
        return ESP_FAIL;
    }

    if (!(temp = cJSON_GetObjectItem(root, "panId")) || sscanf(temp->valuestring, "0x%hx", &param->panid) != 1) {
        param->check = FORM_ERROR_NETWORK_PANID;
        return ESP_FAIL;
    }

    if (!(temp = cJSON_GetObjectItem(root, "extPanId")) || strlen(temp->valuestring) != OT_EXT_PAN_ID_SIZE * 2 ||
        string_to_hex(temp->valuestring, param->extended_panid.m8, OT_EXT_PAN_ID_SIZE)) {
        param->check = FORM_ERROR_NETWORK_EXTPANID;
        return ESP_FAIL;
    }

    if ((temp = cJSON_GetObjectItem(root, "prefix"))) {
        param->on_mesh_prefix = (char *)malloc(strlen(temp->valuestring) + 4);
        memcpy(param->on_mesh_prefix, temp->valuestring, strlen(temp->valuestring) + 1);
    }

    if (!(temp = cJSON_GetObjectItem(root, "networkKey")) || strlen(temp->valuestring) != OT_NETWORK_KEY_SIZE * 2 ||
        string_to_hex(temp->valuestring, param->key.m8, OT_NETWORK_KEY_SIZE)) {
        param->check = FORM_ERROR_NETWORK_KEY;
        return ESP_FAIL;
    }

    if ((temp = cJSON_GetObjectItem(root, "passphrase"))) {
        param->passphrase = (char *)malloc(strlen(temp->valuestring) + 1);
        memcpy(param->passphrase, temp->valuestring, strlen(temp->valuestring) + 1);
    }

    temp = cJSON_GetObjectItem(root, "defaultRoute");
    if (temp == NULL || temp->type == cJSON_NULL)
        param->default_route = false;
    else
        param->default_route = true;

    return ret;
}

void network_form_param_init(thread_network_form_param_t *param)
{
    memset(param, 0x00, sizeof(thread_network_form_param_t));
}

void free_network_form_param(thread_network_form_param_t *param)
{
    free(param->on_mesh_prefix);
    free(param->passphrase);
}

/*----------------------------------------------------------------------
                       Join Thread netWork
-----------------------------------------------------------------------*/
void network_join_param_init(thread_network_join_param_t *param)
{
    memset(param, 0x00, sizeof(thread_network_join_param_t));
}

void free_network_join_param(thread_network_join_param_t *param)
{
    free(param->prefix);
    free(param->pskd);
}

esp_err_t join_param_json_convert2_struct(cJSON *root, thread_network_join_param_t *param)
{
    cJSON *temp = cJSON_GetObjectItem(root, "index");
    if ((temp) && temp->valueint >= 0) {
        param->index = temp->valueint;
    } else {
        return ESP_ERR_INVALID_ARG;
    }

    temp = cJSON_GetObjectItem(root, "credentialType");
    if (temp && temp->valuestring && strlen(temp->valuestring) < sizeof(param->credentialType)) {
        memcpy(param->credentialType, temp->valuestring, strlen(temp->valuestring) + 1);
    } else {
        return ESP_ERR_INVALID_ARG;
    }

    temp = cJSON_GetObjectItem(root, "networkKey");
    if (temp && temp->valuestring && strlen(temp->valuestring) == OT_NETWORK_KEY_SIZE * 2) {
        string_to_hex(temp->valuestring, param->networkKey.m8, OT_NETWORK_KEY_SIZE);
    } else {
        return ESP_ERR_INVALID_ARG;
    }

    temp = cJSON_GetObjectItem(root, "pskd");
    if (temp && temp->valuestring) {
        param->pskd = malloc(strlen(temp->valuestring) + 1);
        memcpy(param->pskd, temp->valuestring, strlen(temp->valuestring) + 1);
    } else {
        return ESP_ERR_INVALID_ARG;
    }

    temp = cJSON_GetObjectItem(root, "prefix");
    if (temp && temp->valuestring) {
        if (!strstr(temp->valuestring, "/")) {
            param->prefix = malloc(strlen(temp->valuestring) + 4);
            memcpy(param->prefix, temp->valuestring, strlen(temp->valuestring) + 1);
            strcat(param->prefix, "/64");
        } else {
            param->prefix = malloc(strlen(temp->valuestring) + 1);
            memcpy(param->prefix, temp->valuestring, strlen(temp->valuestring) + 1);
        }
    } else {
        return ESP_ERR_INVALID_ARG;
    }

    temp = cJSON_GetObjectItem(root, "defaultRoute");
    if (temp && temp->type != cJSON_NULL && temp->valueint)
        param->defaultRoute = true;
    else
        param->defaultRoute = false;
    return ESP_OK;
}
