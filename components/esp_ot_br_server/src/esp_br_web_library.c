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
#include "openthread/platform/radio.h"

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
    hex_to_string(status->rcp.EUI64.m8, format, sizeof(otExtAddress));
    cJSON_AddStringToObject(root, "RCP:EUI64", format);
    sprintf(format, "%d dBm", status->rcp.txpower);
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

    param->channel = cJSON_GetNumberValue(temp);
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

/*----------------------------------------------------------------------
                    Thread network Topology
-----------------------------------------------------------------------*/
/**
 * @brief The function is to initialize a diagnosticTlv list, malloc memory to @param list's members.
 *
 * @param[in] list A pointer to record the diagnosticTlv array.
 * @return ESP_OK represents to succeed int initialize.
 */
esp_err_t init_thread_diagnosticTlv_list(thread_diagnosticTlv_list_t *list)
{
    list->next = NULL;
    list->diagTlv = (otNetworkDiagTlv *)malloc(sizeof(otNetworkDiagTlv));
    if (list->diagTlv == NULL)
        return ESP_FAIL;
    return ESP_OK;
}

esp_err_t append_thread_diagnosticTlv_list(thread_diagnosticTlv_list_t *list, otNetworkDiagTlv diagTlv)
{
    if (list == NULL) {
        ESP_LOGW(LIBRARY_TAG, "thread diagnostic list is NULL.");
        return ESP_FAIL;
    }
    thread_diagnosticTlv_list_t *head = list;
    while (head != NULL && head->next != NULL) { // find the end of list.
        head = head->next;
    }
    thread_diagnosticTlv_list_t *node = (thread_diagnosticTlv_list_t *)malloc(sizeof(thread_diagnosticTlv_list_t));
    if (node != NULL) {
        node->next = NULL;
        node->diagTlv = (otNetworkDiagTlv *)malloc(sizeof(otNetworkDiagTlv));
        if (node->diagTlv != NULL)
            memcpy(node->diagTlv, &diagTlv, sizeof(diagTlv)); /* need to free */
        else {
            ESP_LOGW(LIBRARY_TAG, "Fail to create diagnostic node!");
            return ESP_FAIL;
        }
        head->next = node;
    } else {
        ESP_LOGW(LIBRARY_TAG, "Fail to create diagnostic list node!");
        return ESP_FAIL;
    }
    return ESP_OK;
}

void destroy_thread_diagnosticTlv_list(thread_diagnosticTlv_list_t *list)
{
    if (list == NULL)
        return;
    thread_diagnosticTlv_list_t *pre = list;
    thread_diagnosticTlv_list_t *next = list->next;
    while (next != NULL) {
        free(pre->diagTlv);
        free(pre);
        pre = next;
        next = pre->next;
    }
    free(pre->diagTlv);
    free(pre); // delete the end node
    return;
}

esp_err_t init_thread_diagnosticTlv_set(thread_diagnosticTlv_set_t *set, const char *name)
{
    strcpy(set->name, name);
    time(&set->timeout);
    set->next = NULL;
    set->diagTlv_next = NULL;
    return ESP_OK;
}

/**
 * @brief The function is to update every diagnostic node's timeout, \
 * if node's timeout > DIAGSET_NODE_MAX_TIMEOUT_SECOND, the node's list will be remove.
 *
 * @param[in] set A pointer point to diagnosticTlv set, which records all diagnostic node.
 */
static void keep_diagnosticTlv_node_live(thread_diagnosticTlv_set_t *set)
{
    thread_diagnosticTlv_set_t *head = set;
    time_t current_time;
    time(&current_time);
    while (head != NULL) {
        if ((int)difftime(current_time, head->timeout) >= DIAGSET_NODE_MAX_TIMEOUT_SECOND &&
            head->diagTlv_next != NULL) {
            ESP_LOGW(LIBRARY_TAG, "Node:%s is timeout.\r\n", head->name);
            destroy_thread_diagnosticTlv_list(head->diagTlv_next);
            head->diagTlv_next = NULL;
        }
        head = head->next;
    }
}
esp_err_t update_thread_diagnosticTlv_set(thread_diagnosticTlv_set_t *set, char *name,
                                          thread_diagnosticTlv_list_t *list)
{
    thread_diagnosticTlv_set_t *head = set;
    if (!head) {
        ESP_LOGW(LIBRARY_TAG, "diagnostic set is empty.");
        return ESP_OK;
    }

    keep_diagnosticTlv_node_live(set);

    while (head) {
        if (!strcmp(head->name, name)) /* match */
            break;
        head = head->next;
    }
    if (head == NULL) /* name is mismatch, add new list */
    {
        thread_diagnosticTlv_set_t *node = (thread_diagnosticTlv_set_t *)malloc(sizeof(thread_diagnosticTlv_set_t));
        if (node != NULL) {
            init_thread_diagnosticTlv_set(node, name);
            node->diagTlv_next = list;
            time(&node->timeout);
        } else
            ESP_LOGW(LIBRARY_TAG, "Fail to malloc dignosticTlv set.");
        head = set;
        while (head->next != NULL) head = head->next;
        head->next = node;
        ESP_LOGI(LIBRARY_TAG, "add diagTlv %s to set.", node->name);
    } else /* update diag list */
    {
        destroy_thread_diagnosticTlv_list(head->diagTlv_next);
        head->diagTlv_next = list;
        time(&head->timeout);
        ESP_LOGI(LIBRARY_TAG, "update diagTlv %s.", head->name);
    }
    return ESP_OK;
}

void destroy_thread_diagnosticTlv_set(thread_diagnosticTlv_set_t *set)
{
    if (set == NULL)
        return;
    thread_diagnosticTlv_set_t *pre = set;
    thread_diagnosticTlv_set_t *next = set->next;
    while (next != NULL) {
        destroy_thread_diagnosticTlv_list(pre->diagTlv_next);
        free(pre);
        pre = next;
        next = pre->next;
    }
    destroy_thread_diagnosticTlv_list(pre->diagTlv_next); // destory the last node
    free(pre);
    return;
}

static cJSON *RouteData2Json(const otNetworkDiagRouteData aRouteData)
{
    cJSON *routeData = cJSON_CreateObject();

    cJSON_AddItemToObject(routeData, "RouteId", cJSON_CreateNumber(aRouteData.mRouterId));
    cJSON_AddItemToObject(routeData, "LinkQualityOut", cJSON_CreateNumber(aRouteData.mLinkQualityOut));
    cJSON_AddItemToObject(routeData, "LinkQualityIn", cJSON_CreateNumber(aRouteData.mLinkQualityIn));
    cJSON_AddItemToObject(routeData, "RouteCost", cJSON_CreateNumber(aRouteData.mRouteCost));

    return routeData;
}

static cJSON *Route2Json(const otNetworkDiagRoute aRoute)
{
    cJSON *route = cJSON_CreateObject();

    cJSON_AddItemToObject(route, "IdSequence", cJSON_CreateNumber(aRoute.mIdSequence));

    cJSON *RouteData = cJSON_CreateArray();
    for (uint16_t i = 0; i < aRoute.mRouteCount; ++i) {
        cJSON *RouteDatavalue = RouteData2Json(aRoute.mRouteData[i]);
        cJSON_AddItemToArray(RouteData, RouteDatavalue);
    }

    cJSON_AddItemToObject(route, "RouteData", RouteData);

    return route;
}

static cJSON *LeaderData2Json(const otLeaderData aLeaderData)
{
    cJSON *leaderData = cJSON_CreateObject();

    cJSON_AddItemToObject(leaderData, "PartitionId", cJSON_CreateNumber(aLeaderData.mPartitionId));
    cJSON_AddItemToObject(leaderData, "Weighting", cJSON_CreateNumber(aLeaderData.mWeighting));
    cJSON_AddItemToObject(leaderData, "DataVersion", cJSON_CreateNumber(aLeaderData.mDataVersion));
    cJSON_AddItemToObject(leaderData, "StableDataVersion", cJSON_CreateNumber(aLeaderData.mStableDataVersion));
    cJSON_AddItemToObject(leaderData, "LeaderRouterId", cJSON_CreateNumber(aLeaderData.mLeaderRouterId));

    return leaderData;
}

static cJSON *Mode2Json(const otLinkModeConfig aMode)
{
    cJSON *mode = cJSON_CreateObject();

    cJSON_AddItemToObject(mode, "RxOnWhenIdle", cJSON_CreateNumber(aMode.mRxOnWhenIdle));
    cJSON_AddItemToObject(mode, "DeviceType", cJSON_CreateNumber(aMode.mDeviceType));
    cJSON_AddItemToObject(mode, "NetworkData", cJSON_CreateNumber(aMode.mNetworkData));

    return mode;
}

static cJSON *Connectivity2Json(const otNetworkDiagConnectivity aConnectivity)
{
    cJSON *connectivity = cJSON_CreateObject();

    cJSON_AddItemToObject(connectivity, "ParentPriority", cJSON_CreateNumber(aConnectivity.mParentPriority));
    cJSON_AddItemToObject(connectivity, "LinkQuality3", cJSON_CreateNumber(aConnectivity.mLinkQuality3));
    cJSON_AddItemToObject(connectivity, "LinkQuality2", cJSON_CreateNumber(aConnectivity.mLinkQuality2));
    cJSON_AddItemToObject(connectivity, "LinkQuality1", cJSON_CreateNumber(aConnectivity.mLinkQuality1));
    cJSON_AddItemToObject(connectivity, "LeaderCost", cJSON_CreateNumber(aConnectivity.mLeaderCost));
    cJSON_AddItemToObject(connectivity, "IdSequence", cJSON_CreateNumber(aConnectivity.mIdSequence));
    cJSON_AddItemToObject(connectivity, "ActiveRouters", cJSON_CreateNumber(aConnectivity.mActiveRouters));
    cJSON_AddItemToObject(connectivity, "SedBufferSize", cJSON_CreateNumber(aConnectivity.mSedBufferSize));
    cJSON_AddItemToObject(connectivity, "SedDatagramCount", cJSON_CreateNumber(aConnectivity.mSedDatagramCount));

    return connectivity;
}

static cJSON *IpAddr2Json(const otIp6Address aAddress)
{
    char output[64];
    otIp6AddressToString(&aAddress, output, OT_IP6_ADDRESS_STRING_SIZE);
    return cJSON_CreateString(output);
}

static cJSON *MacCounters2Json(const otNetworkDiagMacCounters aMacCounters)
{
    cJSON *macCounters = cJSON_CreateObject();

    cJSON_AddItemToObject(macCounters, "IfInUnknownProtos", cJSON_CreateNumber(aMacCounters.mIfInUnknownProtos));
    cJSON_AddItemToObject(macCounters, "IfInErrors", cJSON_CreateNumber(aMacCounters.mIfInErrors));
    cJSON_AddItemToObject(macCounters, "IfOutErrors", cJSON_CreateNumber(aMacCounters.mIfOutErrors));
    cJSON_AddItemToObject(macCounters, "IfInUcastPkts", cJSON_CreateNumber(aMacCounters.mIfInUcastPkts));
    cJSON_AddItemToObject(macCounters, "IfInBroadcastPkts", cJSON_CreateNumber(aMacCounters.mIfInBroadcastPkts));
    cJSON_AddItemToObject(macCounters, "IfInDiscards", cJSON_CreateNumber(aMacCounters.mIfInDiscards));
    cJSON_AddItemToObject(macCounters, "IfOutUcastPkts", cJSON_CreateNumber(aMacCounters.mIfOutUcastPkts));
    cJSON_AddItemToObject(macCounters, "IfOutBroadcastPkts", cJSON_CreateNumber(aMacCounters.mIfOutBroadcastPkts));
    cJSON_AddItemToObject(macCounters, "IfOutDiscards", cJSON_CreateNumber(aMacCounters.mIfOutDiscards));

    return macCounters;
}

static cJSON *ChildTableEntry2Json(const otNetworkDiagChildEntry aChildEntry)
{
    cJSON *childEntry = cJSON_CreateObject();

    cJSON_AddItemToObject(childEntry, "ChildId", cJSON_CreateNumber(aChildEntry.mChildId));
    cJSON_AddItemToObject(childEntry, "Timeout", cJSON_CreateNumber(aChildEntry.mTimeout));

    cJSON *mode = Mode2Json(aChildEntry.mMode);
    cJSON_AddItemToObject(childEntry, "Mode", mode);

    return childEntry;
}

// cJSON *dailnosticTlv_set_convert2_json(thread_diagnosticTlv_set_t *set)
// {
//     cJSON *root = cJSON_CreateArray();
//     char output[256];
//     if (set == NULL)
//         return NULL;
//     thread_diagnosticTlv_set_t *head = set->next;
//     printf("root: %p\n", root);
//     while (head != NULL) {
//         cJSON *child = cJSON_CreateObject();
//         thread_diagnosticTlv_list_t *list = head->diagTlv_next;
//         while (list != NULL) {
//             switch (list->diagTlv->mType) {
//             // case OT_NETWORK_DIAGNOSTIC_TLV_EXT_ADDRESS: {
//             //     hex_to_string(list->diagTlv->mData.mExtAddress.m8, output, OT_EXT_ADDRESS_SIZE);
//             //     printf("before: %p\n", root);
//             //     cJSON_AddItemToObject(child, "ExtAddress", cJSON_CreateString(output));
//             //     printf("after: %p\n", root);
//             //     break;
//             // }
//             // case OT_NETWORK_DIAGNOSTIC_TLV_SHORT_ADDRESS:
//             //     cJSON_AddItemToObject(child, "Rloc16", cJSON_CreateNumber(list->diagTlv->mData.mAddr16));
//             //     break;
//             // case OT_NETWORK_DIAGNOSTIC_TLV_MODE:
//             //     cJSON_AddItemToObject(child, "Mode", Mode2Json(list->diagTlv->mData.mMode));
//             //     break;
//             // case OT_NETWORK_DIAGNOSTIC_TLV_TIMEOUT:
//             //     cJSON_AddItemToObject(child, "Timeout", cJSON_CreateNumber(list->diagTlv->mData.mTimeout));
//             //     break;
//             // case OT_NETWORK_DIAGNOSTIC_TLV_CONNECTIVITY:
//             //     cJSON_AddItemToObject(child, "Connectivity",
//             Connectivity2Json(list->diagTlv->mData.mConnectivity));
//             //     break;
//             // case OT_NETWORK_DIAGNOSTIC_TLV_ROUTE:
//             //     cJSON_AddItemToObject(child, "Route", Route2Json(list->diagTlv->mData.mRoute));
//             //     break;
//             // case OT_NETWORK_DIAGNOSTIC_TLV_LEADER_DATA:
//             //     cJSON_AddItemToObject(child, "LeaderData", LeaderData2Json(list->diagTlv->mData.mLeaderData));
//             //     break;
//             // case OT_NETWORK_DIAGNOSTIC_TLV_NETWORK_DATA:
//             //     hex_to_string(list->diagTlv->mData.mNetworkData.m8, output,
//             //     list->diagTlv->mData.mNetworkData.mCount); cJSON_AddItemToObject(child, "NetworkData",
//             //     cJSON_CreateString(output)); break;
//             case OT_NETWORK_DIAGNOSTIC_TLV_IP6_ADDR_LIST: {
//                 cJSON *addrList = cJSON_CreateArray();
//                 if (list->diagTlv->mData.mIp6AddrList.mCount <= 0 || list->diagTlv->mData.mIp6AddrList.mCount >= 15)
//                     break;
//                 for (uint16_t i = 0; i < list->diagTlv->mData.mIp6AddrList.mCount; ++i) {
//                     cJSON_AddItemToArray(addrList, IpAddr2Json(list->diagTlv->mData.mIp6AddrList.mList[i]));
//                 }
//                 cJSON_AddItemToObject(child, "IP6AddressList", addrList);
//                 break;
//             }
//             // case OT_NETWORK_DIAGNOSTIC_TLV_MAC_COUNTERS:
//             //     cJSON_AddItemToObject(child, "MACCounters", MacCounters2Json(list->diagTlv->mData.mMacCounters));
//             //     break;
//             // case OT_NETWORK_DIAGNOSTIC_TLV_BATTERY_LEVEL:
//             //     cJSON_AddItemToObject(child, "BatteryLevel",
//             cJSON_CreateNumber(list->diagTlv->mData.mBatteryLevel));
//             //     break;
//             // case OT_NETWORK_DIAGNOSTIC_TLV_SUPPLY_VOLTAGE:
//             //     cJSON_AddItemToObject(child, "SupplyVoltage",
//             //     cJSON_CreateNumber(list->diagTlv->mData.mSupplyVoltage)); break;
//             case OT_NETWORK_DIAGNOSTIC_TLV_CHILD_TABLE: {
//                 cJSON *tableList = cJSON_CreateArray();
//                 for (uint16_t i = 0; i < list->diagTlv->mData.mChildTable.mCount; ++i) {
//                     cJSON_AddItemToArray(tableList,
//                     ChildTableEntry2Json(list->diagTlv->mData.mChildTable.mTable[i]));
//                 }
//                 cJSON_AddItemToObject(child, "ChildTable", tableList);
//                 break;
//             }
//             // case OT_NETWORK_DIAGNOSTIC_TLV_CHANNEL_PAGES:
//             //     hex_to_string(list->diagTlv->mData.mChannelPages.m8, output,
//             //     list->diagTlv->mData.mChannelPages.mCount); cJSON_AddItemToObject(child, "ChannelPages",
//             //     cJSON_CreateString(output)); break;
//             // case OT_NETWORK_DIAGNOSTIC_TLV_MAX_CHILD_TIMEOUT:
//             //     cJSON_AddItemToObject(child, "MaxChildTimeout",
//             //                           cJSON_CreateNumber(list->diagTlv->mData.mMaxChildTimeout));
//             //     break;
//             default:
//                 break;
//             }
//             list = list->next;
//         }
//         printf("end: %p\n", root);
//         if (head->diagTlv_next != NULL) /* avoid to add empty child. */
//             cJSON_AddItemToArray(root, child);
//         head = head->next;
//     }
//     printf("root:%p, size:%d\n", root, cJSON_GetArraySize(root));
//     return root;
// }

cJSON *dailnosticTlv_set_convert2_json(thread_diagnosticTlv_set_t *set)
{
    cJSON *root = cJSON_CreateArray();
    char output[256];
    if (set == NULL)
        return NULL;
    thread_diagnosticTlv_set_t *head = set->next;
    printf("root: %p\n", root);
    cJSON *parent = root;
    while (head != NULL) {
        printf("%s:%d   %p\n", __func__, __LINE__, head->next);
        cJSON *child = cJSON_CreateObject();
        printf("%s:%d   %p\n", __func__, __LINE__, head->next);
        thread_diagnosticTlv_list_t *list = head->diagTlv_next;
        printf("%s:%d  %p\n", __func__, __LINE__, head->next);
        printf("before: %d: %d\n", __LINE__, heap_caps_get_free_size(MALLOC_CAP_8BIT));
        while (list != NULL) {
            if (list->diagTlv->mType == OT_NETWORK_DIAGNOSTIC_TLV_EXT_ADDRESS) {
                hex_to_string(list->diagTlv->mData.mExtAddress.m8, output, OT_EXT_ADDRESS_SIZE);
                cJSON_AddItemToObject(child, "ExtAddress", cJSON_CreateString(output));
                printf("%s:%d  %p\n", __func__, __LINE__, head->next);
                printf("address: %p\n", root);
            } else if (list->diagTlv->mType == OT_NETWORK_DIAGNOSTIC_TLV_SHORT_ADDRESS) {
                cJSON_AddItemToObject(child, "Rloc16", cJSON_CreateNumber(list->diagTlv->mData.mAddr16));
                printf("%s:%d  %p\n", __func__, __LINE__, head->next);
            } else if (list->diagTlv->mType == OT_NETWORK_DIAGNOSTIC_TLV_MODE) {
                cJSON_AddItemToObject(child, "Mode", Mode2Json(list->diagTlv->mData.mMode));
                printf("%s:%d  %p\n", __func__, __LINE__, head->next);
            } else if (list->diagTlv->mType == OT_NETWORK_DIAGNOSTIC_TLV_TIMEOUT) {
                cJSON_AddItemToObject(child, "Timeout", cJSON_CreateNumber(list->diagTlv->mData.mTimeout));
                printf("%s:%d  %p\n", __func__, __LINE__, head->next);
            } else if (list->diagTlv->mType == OT_NETWORK_DIAGNOSTIC_TLV_CONNECTIVITY) {
                cJSON_AddItemToObject(child, "Connectivity", Connectivity2Json(list->diagTlv->mData.mConnectivity));
                printf("%s:%d  %p\n", __func__, __LINE__, head->next);
            } else if (list->diagTlv->mType == OT_NETWORK_DIAGNOSTIC_TLV_ROUTE) {
                cJSON_AddItemToObject(child, "Route", Route2Json(list->diagTlv->mData.mRoute));
                printf("%s:%d  %p\n", __func__, __LINE__, head->next);
            } else if (list->diagTlv->mType == OT_NETWORK_DIAGNOSTIC_TLV_LEADER_DATA) {
                cJSON_AddItemToObject(child, "LeaderData", LeaderData2Json(list->diagTlv->mData.mLeaderData));
                printf("%s:%d  %p\n", __func__, __LINE__, head->next);
            } else if (list->diagTlv->mType == OT_NETWORK_DIAGNOSTIC_TLV_NETWORK_DATA) {
                hex_to_string(list->diagTlv->mData.mNetworkData.m8, output, list->diagTlv->mData.mNetworkData.mCount);
                printf("%s:%d  %p\n", __func__, __LINE__, head->next);
                cJSON_AddItemToObject(child, "NetworkData", cJSON_CreateString(output));
                printf("%s:%d  %p\n", __func__, __LINE__, head->next);
            } else if (list->diagTlv->mType == OT_NETWORK_DIAGNOSTIC_TLV_IP6_ADDR_LIST) {
                cJSON *addrList = cJSON_CreateArray();
                if (list->diagTlv->mData.mIp6AddrList.mCount <= 0 || list->diagTlv->mData.mIp6AddrList.mCount >= 15)
                    break;
                for (uint16_t i = 0; i < list->diagTlv->mData.mIp6AddrList.mCount; ++i) {
                    cJSON_AddItemToArray(addrList, IpAddr2Json(list->diagTlv->mData.mIp6AddrList.mList[i]));
                }
                cJSON_AddItemToObject(child, "IP6AddressList", addrList);
            }
            // else if (list->diagTlv->mType == OT_NETWORK_DIAGNOSTIC_TLV_MAC_COUNTERS) {
            //     cJSON_AddItemToObject(child, "MACCounters", MacCounters2Json(list->diagTlv->mData.mMacCounters));
            // } else if (list->diagTlv->mType == OT_NETWORK_DIAGNOSTIC_TLV_BATTERY_LEVEL) {
            //     cJSON_AddItemToObject(child, "BatteryLevel", cJSON_CreateNumber(list->diagTlv->mData.mBatteryLevel));
            // } else if (list->diagTlv->mType == OT_NETWORK_DIAGNOSTIC_TLV_SUPPLY_VOLTAGE) {
            //     cJSON_AddItemToObject(child, "SupplyVoltage",
            //     cJSON_CreateNumber(list->diagTlv->mData.mSupplyVoltage));
            // }
            else if (list->diagTlv->mType == OT_NETWORK_DIAGNOSTIC_TLV_CHILD_TABLE) {
                cJSON *tableList = cJSON_CreateArray();
                for (uint16_t i = 0; i < list->diagTlv->mData.mChildTable.mCount; ++i) {
                    cJSON_AddItemToArray(tableList, ChildTableEntry2Json(list->diagTlv->mData.mChildTable.mTable[i]));
                }
                cJSON_AddItemToObject(child, "ChildTable", tableList);
            }
            // else if (list->diagTlv->mType == OT_NETWORK_DIAGNOSTIC_TLV_CHANNEL_PAGES) {
            //     hex_to_string(list->diagTlv->mData.mChannelPages.m8, output,
            //     list->diagTlv->mData.mChannelPages.mCount); cJSON_AddItemToObject(child, "ChannelPages",
            //     cJSON_CreateString(output));
            // } else if (list->diagTlv->mType == OT_NETWORK_DIAGNOSTIC_TLV_MAX_CHILD_TIMEOUT) {
            //     cJSON_AddItemToObject(child, "MaxChildTimeout",
            //                           cJSON_CreateNumber(list->diagTlv->mData.mMaxChildTimeout));
            // }
            else {
            }
            printf("list: %p\n", root);
            list = list->next;
            printf("next: %p\n", root);
        }
        printf("after %d: %d\n", __LINE__, heap_caps_get_free_size(MALLOC_CAP_8BIT));
        printf("end: root %p, parent: %p\n", root, parent);
        if (child) /* avoid to add empty child. */
        {
            cJSON_AddItemToArray(root, child);
            printf("add child size:%d\n", cJSON_GetArraySize(root));
        }
        printf("%s:%d  %p\n", __func__, __LINE__, head);
        head = head->next;
        printf("%s:%d  %p\n", __func__, __LINE__, head);
    }
    ESP_EARLY_LOGI("--->11", "root:%p, size:%d\n", root, cJSON_GetArraySize(root));
    return root;
}

cJSON *thread_node_struct_convert2_json(thread_node_informaiton_t *node)
{
    cJSON *root = cJSON_CreateObject();

    char format[64];
    cJSON_AddStringToObject(root, "NetworkName", node->network_name.m8);

    if (hex_to_string(node->extended_panid.m8, format, OT_EXT_PAN_ID_SIZE)) {
        ESP_LOGW(LIBRARY_TAG, "Fail to convert extended panid.");
        cJSON_Delete(root);
        return NULL;
    }
    cJSON_AddStringToObject(root, "ExtPanId", format);

    if (hex_to_string(node->extended_address.m8, format, OT_EXT_ADDRESS_SIZE)) {
        ESP_LOGW(LIBRARY_TAG, "Fail to convert extended address.");
        cJSON_Delete(root);
        return NULL;
    }
    cJSON_AddStringToObject(root, "ExtAddress", format);

    otIp6AddressToString((const otIp6Address *)&node->rloc_address, format, OT_IP6_ADDRESS_STRING_SIZE);
    cJSON_AddStringToObject(root, "RlocAddress", format);

    cJSON_AddItemToObject(root, "LeaderData", LeaderData2Json(node->leader_data));

    cJSON_AddNumberToObject(root, "State", node->role);
    cJSON_AddNumberToObject(root, "Rloc16", node->rloc16);
    cJSON_AddNumberToObject(root, "NumOfRouter", node->router_number);

    return root;
}