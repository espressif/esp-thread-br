/*
 * SPDX-FileCopyrightText: 2021-2022 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: CC0-1.0
 *
 * OpenThread Command Line Example
 *
 * This example code is in the Public Domain (or CC0 licensed, at your option.)
 *
 * Unless required by applicable law or agreed to in writing, this
 * software is distributed on an "AS IS" BASIS, WITHOUT WARRANTIES OR
 * CONDITIONS OF ANY KIND, either express or implied.
 */

#include "esp_br_web_library.h"
#include "esp_check.h"
#include "esp_err.h"
#include "esp_log.h"
#include "malloc.h"
#include "stdint.h"
#include "stdio.h"
#include "stdlib.h"
#include "string.h"

#define LIBRARY_TAG "web_library"

// convert variable name to string
#define VARIABLE_NAME(name) (#name)

/*---------------------------------------------------------------------------------
                                usual method
---------------------------------------------------------------------------------*/
/**
 * @brief The function is to convert bytes to hex's string
 * @param[in]   bytes   An unsigned int array of bytes.
 * @param[out]  str     A string to save the @param bytes's hex,whose size is @param bytes *2.
 * @param[in]   size    The size of bytes.
 * @return ESP_OK: succeed in convert type, otherwise, fail to convert type.
 */
esp_err_t bytes_to_hexstring(uint8_t bytes[], char str[], size_t size)
{
    if (bytes == NULL)
        return ESP_FAIL;
    for (int i = 0, j = 0; i < size * 2; i += 2, j++) {
        str[i] = (bytes[j] & (0xf0)) >> 4;
        if (str[i] <= 9)
            str[i] = str[i] + '0';
        else
            str[i] = str[i] - 10 + 'a';

        str[i + 1] = (bytes[j] & (0x0f));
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
 * @param[in] str       A string which will be converted to bytes.
 * @param[out] bytes    A array to save @param str's byte type.
 * @param[in] size      The size of @param str.
 * @return ESP_OK: succeed in convert type, otherwise fail to convert type.
 */
esp_err_t hexstring_to_bytes(char str[], uint8_t bytes[], size_t size)
{
    if (strlen(str) != size * 2)
        return ESP_FAIL;
    for (int i = 0, j = 0; j < size; i += 2, j++) {
        bytes[j] = 0;
        if (str[i] >= '0' && str[i] <= '9')
            bytes[j] = (str[i] - '0') << 4;
        else if (str[i] >= 'a' && str[i] <= 'f')
            bytes[j] = (str[i] - 'a' + 10) << 4;
        else if (str[i] >= 'A' && str[i] <= 'F')
            bytes[j] = (str[i] - 'A' + 10) << 4;
        else
            return ESP_FAIL;

        if (str[i + 1] >= '0' && str[i + 1] <= '9')
            bytes[j] = (bytes[j] & 0xf0) | ((str[i + 1] - '0') & 0x0f);
        else if (str[i + 1] >= 'a' && str[i + 1] <= 'f')
            bytes[j] = (bytes[j] & 0xf0) | ((str[i + 1] + 10 - '0') & 0x0f);
        else if (str[i + 1] >= 'A' && str[i + 1] <= 'F')
            bytes[j] = (bytes[j] & 0xf0) | ((str[i + 1] + 10 - 'A') & 0x0f);
        else
            return ESP_FAIL;
    }
    return ESP_OK;
}

/*---------------------------------------------------------------------------------
                               thread_status
---------------------------------------------------------------------------------*/
/**
 * @brief The function is to convert the struct of openthread status to json type
 *
 * @param[in] status A pointer of thread_avai_network_t, whichi points to the address of a status's instance
 * @return The cJSON type of openthread status.
 * @note return such as:
 * {
      "ipv6": {
        "link_local_address":	"fe80:0:0:0:78a1:d169:3527:868e",
        "local_address":		"fd3e:a1:664a:1:f495:113e:f919:d4e3",
        "mesh_local_address":	"fdee:c9fa:497b:93f4:72c:703b:d2d5:f53b",
        "mesh_local_prefix":	"fdee:c9fa:497b:93f4::/64"

        },
      "network":{
         "name": 			"OpenThread-b91e",
         "panid": 			"0xb91e",
         "partition_id": 	"337494241",
         "xpanid":		"487f:73e0::/25"
        },
      "information":{
          "version":     		 "3",
          "version_api":  	"29",
          "PSKc": 			"2226:bea9:8819:102e:bac2:4b16:776b:3189"
        },
      "rcp":{
            "channel":      "23",
            "state":        "leader",
            "EUI64":        "84f7:3a0:65:7a14:7f2a:840:7cc6:fd3f",
            "txpower":    "127",
         "version":"openthread-esp32/20f5e180ee-; esp32h2;  2022-0W (1262285) OPENTHREAD: Dropping unsupported mldv2
 record of type 6 6-14 06:24:58 UTC"
        },
      "wpan": {
            "service":      "associated"
            }
        }
 */

#define CREATE_JSON_CHILD_TIEM(child_json, to_json, from_struct, type, element) \
    cJSON *child_json = cJSON_CreateObject();                                   \
    if (child_json)                                                             \
        cJSON_AddItemToObject(to_json, #element, child_json);

cJSON *ot_status_struct_convert2_json(openthread_status_t *status)
{
    cJSON *root = cJSON_CreateObject();

    CREATE_JSON_CHILD_TIEM(json_ipv6, root, status, thread_ipv6_status_t, ipv6);
    char address[OT_IP6_ADDRESS_STRING_SIZE];
    char prefix[OT_IP6_PREFIX_STRING_SIZE];
    otIp6AddressToString((const otIp6Address *)&status->ipv6.link_local_address, address, OT_IP6_ADDRESS_STRING_SIZE);
    cJSON_AddStringToObject(json_ipv6, "link_local_address", address);

    otIp6AddressToString((const otIp6Address *)&status->ipv6.local_address, address, OT_IP6_ADDRESS_STRING_SIZE);
    cJSON_AddStringToObject(json_ipv6, "local_address", address);

    otIp6AddressToString((const otIp6Address *)&status->ipv6.mesh_local_address, address, OT_IP6_ADDRESS_STRING_SIZE);
    cJSON_AddStringToObject(json_ipv6, "mesh_local_address", address);

    otIp6PrefixToString((const otIp6Prefix *)&status->ipv6.mesh_local_prefix, prefix, OT_IP6_PREFIX_STRING_SIZE);
    cJSON_AddStringToObject(json_ipv6, "mesh_local_prefix", prefix);

    char format[64];
    CREATE_JSON_CHILD_TIEM(json_network, root, status, thread_network_status_t, network);
    sprintf(format, "%s", status->network.name.m8);
    cJSON_AddStringToObject(json_network, "name", format);
    sprintf(format, "0x%x", status->network.panid);
    cJSON_AddStringToObject(json_network, "panid", format);
    sprintf(format, "%d", status->network.partition_id);
    cJSON_AddStringToObject(json_network, "partition_id", format);
    otIp6PrefixToString((const otIp6Prefix *)&status->network.xpanid, prefix, OT_IP6_PREFIX_STRING_SIZE);
    cJSON_AddStringToObject(json_network, "xpanid", prefix);

    CREATE_JSON_CHILD_TIEM(json_info, root, status, thread_information_status_t, information);
    sprintf(format, "%d", status->information.version);
    cJSON_AddStringToObject(json_info, "version", format);
    sprintf(format, "%d", status->information.version_api);
    cJSON_AddStringToObject(json_info, "version_api", format);
    otIp6AddressToString((const otIp6Address *)&status->information.PSKc, address, OT_IP6_ADDRESS_STRING_SIZE);
    cJSON_AddStringToObject(json_info, "PSKc", address);

    CREATE_JSON_CHILD_TIEM(json_rcp, root, status, thread_rcp_status_t, rcp);
    sprintf(format, "%d", status->rcp.channel);
    cJSON_AddStringToObject(json_rcp, "channel", format);
    cJSON_AddStringToObject(json_rcp, "state", otThreadDeviceRoleToString(status->rcp.state));
    otIp6AddressToString((const otIp6Address *)&status->rcp.EUI64, address, OT_IP6_ADDRESS_STRING_SIZE);
    cJSON_AddStringToObject(json_rcp, "EUI64", address);
    sprintf(format, "%d", status->rcp.txpower);
    cJSON_AddStringToObject(json_rcp, "txpower", format);
    cJSON_AddStringToObject(json_rcp, "version", status->rcp.version);

    CREATE_JSON_CHILD_TIEM(json_wpan, root, status, thread_wpan_status_t, wpan);
    cJSON_AddStringToObject(json_wpan, "service", status->wpan.service);

    return root;
}

/**
 * @brief The function is to convert the json type of openthread status to struct.
 *
 * @param[in] root The json type of openthread status
 * @return A struct of @param root.
 * @note the return value is created by malloc , which requires to fee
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
    if (status->rcp.version != NULL)
        free(status->rcp.version);
}

/*----------------------------------------------------------------------
                       Scan Thread netWork
-----------------------------------------------------------------------*/
/**
 * @brief The function is to convert the struct of openthread availabel network to json type
 *
 * @param[in] network a pointer of thread_avai_network_t, whichi points to the address of a availabel network's instance
 * @return thread_avai_network_t struct  for @param root
 * @note return json:
 * {
    "id":           "1",
    "NetworkName":  "OpenThread-73e0",
    "ExtendedPanId": "dead00beef00cafe",
    "PanId":        "0x1234",
    "ExtAddress":   "3ac7652ac0c19d21",
    "Channel":      "21",
    "Rssi":         "-61",
    "LQI":          "0"
    }
 *
 */
cJSON *network_struct_convert2_json(thread_network_information_t *network)
{
    cJSON *root = cJSON_CreateObject();

    char format[64];
    sprintf(format, "%d", network->id);
    cJSON_AddStringToObject(root, "id", format);
    cJSON_AddStringToObject(root, "NetworkName", network->network_name.m8);

    if (bytes_to_hexstring(network->extended_panid.m8, format, sizeof(network->extended_panid.m8))) {
        ESP_LOGW(LIBRARY_TAG, "Fail to convert extended panid.");
        return root;
    }
    cJSON_AddStringToObject(root, "ExtendedPanId", format);

    sprintf(format, "0x%04x", network->panid);
    cJSON_AddStringToObject(root, "PanId", format);

    if (bytes_to_hexstring(network->extended_address.m8, format, sizeof(network->extended_address.m8))) {
        ESP_LOGW(LIBRARY_TAG, "Fail to convert extended address.");
        return root;
    }
    cJSON_AddStringToObject(root, "ExtAddress", format);

    sprintf(format, "%d", network->channel);
    cJSON_AddStringToObject(root, "Channel", format);

    sprintf(format, "%d", network->rssi);
    cJSON_AddStringToObject(root, "Rssi", format);

    sprintf(format, "%d", network->lqi);
    cJSON_AddStringToObject(root, "LQI", format);

    return root;
}

/**
 * @brief The function is to convert the json type of openthread availabel network to struct
 *
 * @param[in] root the json message of openthread availabel network
 * @return thread_avai_network_t struct  for @param root
 * @note the return value is created by malloc , which requires to fee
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
        if (hexstring_to_bytes(temp->valuestring, network.extended_panid.m8, OT_EXT_PAN_ID_SIZE)) {
            ESP_LOGW(LIBRARY_TAG, "Fail to convert extended_panid!");
            return network;
        }
    }

    if (!(temp = cJSON_GetObjectItem(root, "extended_address"))) {
        if (hexstring_to_bytes(temp->valuestring, network.extended_address.m8, OT_EXT_ADDRESS_SIZE)) {
            ESP_LOGW(LIBRARY_TAG, "Fail to convert extended_address!");
            return network;
        }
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
 * @param[in] list A pointer represents the head of thead network list, which is required to point to actual address.
 * @return ESP_OK : succeed to initialize ,otherwise fial to initialize.
 * @note the ptr of list needs to malloc memeory before this
 */
esp_err_t init_available_thread_networks_list(thread_network_list_t *list)
{
    list->next = NULL;
    list->network = (thread_network_information_t *)malloc(sizeof(thread_network_information_t));
    if (list->network == NULL)
        return ESP_FAIL;
    return ESP_OK;
}

/**
 * @brief The function is to append available thread network to networksList.
 *
 * @param[in] list      A pointer of thread network list's head.
 * @param[in] network   A instance of thread_avai_network_t, which will be added to the end of @param list.
 * @return ESP_OK : succeed to add
 * @return ESP_FAIL : fial to add
 */
esp_err_t append_available_thread_networks_list(thread_network_list_t *list, thread_network_information_t network)
{
    if (list == NULL) {
        ESP_LOGW(LIBRARY_TAG, "The available network list is NULL.");
        return ESP_FAIL;
    }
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
            ESP_LOGW(LIBRARY_TAG, "Fail to create network node!");
            return ESP_FAIL;
        }
        head->next = node;
    } else {
        ESP_LOGW(LIBRARY_TAG, "Fail to create networklsit node!");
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
 * @param[in] content the cJSON type of network's paramter,
 *  such as,
 *  {"form":
 *      {   "network_name":"OpenThread-0x99",
 *          "extended_panid":"1111111122222222",
 *          "panid":"0x1234",
 *          "passphrase":"j01Nme",
 *          "key":"00112233445566778899aabbccddeeff",
 *          "channel":"15",
 *          "on_mesh_prefix":"fd11:22::",
 *          "default_route":"on"
 *      }
 *  }
 * @return struct of thread network form parameter
 */
thread_network_form_param_t form_param_json_convert2_struct(cJSON *content)
{
    thread_network_form_param_t param;
    param.check = FORM_ERROR_NONE;
    cJSON *form = cJSON_GetObjectItem(content, "form");
    if (!(form)) {
        param.check = FORM_ERROR_TYPE;
        return param;
    }

    cJSON *temp = cJSON_GetObjectItem(form, "network_name");
    if (!(temp) || strlen(temp->valuestring) > sizeof(otNetworkName)) {
        param.check = FORM_ERROR_NETWORK_NAME;
        return param;
    } else
        memcpy(param.network_name.m8, temp->valuestring,
               sizeof(otNetworkName) < strlen(temp->valuestring) + 1 ? sizeof(otNetworkName)
                                                                     : strlen(temp->valuestring) + 1);

    if (!(temp = cJSON_GetObjectItem(form, "channel"))) {
        param.check = FORM_ERROR_NETWORK_CHANNEL;
        return param;
    }
    param.channel = 0;
    while (*temp->valuestring != '\0') param.channel = param.channel * 10 + *(temp->valuestring++) - '0';
    if (param.channel < 11 || param.channel > 26) {
        param.check = FORM_ERROR_NETWORK_CHANNEL;
        return param;
    }

    if (!(temp = cJSON_GetObjectItem(form, "panid")) || sscanf(temp->valuestring, "0x%hx", &param.panid) != 1) {
        param.check = FORM_ERROR_NETWORK_PANID;
        return param;
    }

    if (!(temp = cJSON_GetObjectItem(form, "extended_panid")) || strlen(temp->valuestring) != OT_EXT_PAN_ID_SIZE * 2 ||
        hexstring_to_bytes(temp->valuestring, param.extended_panid.m8, OT_EXT_PAN_ID_SIZE)) {
        param.check = FORM_ERROR_NETWORK_EXTPANID;
        return param;
    }

    if ((temp = cJSON_GetObjectItem(form, "on_mesh_prefix"))) {
        param.on_mesh_prefix = (char *)malloc(strlen(temp->valuestring) + 5);
        memcpy(param.on_mesh_prefix, temp->valuestring, strlen(temp->valuestring) + 1);
    }

    if (!(temp = cJSON_GetObjectItem(form, "key")) || strlen(temp->valuestring) != OT_NETWORK_KEY_SIZE * 2 ||
        hexstring_to_bytes(temp->valuestring, param.key.m8, OT_NETWORK_KEY_SIZE)) {
        param.check = FORM_ERROR_NETWORK_KEY;
        return param;
    }

    if ((temp = cJSON_GetObjectItem(form, "passphrase"))) {
        param.passphrase = (char *)malloc(strlen(temp->valuestring) + 1);
        memcpy(param.passphrase, temp->valuestring, strlen(temp->valuestring) + 1);
    }

    temp = cJSON_GetObjectItem(form, "default_route");
    if (temp == NULL || temp->type == cJSON_NULL)
        param.default_route = false;
    else
        param.default_route = true;

    return param;
}

void free_network_form_param(thread_network_form_param_t *param)
{
    free(param->on_mesh_prefix);
    free(param->passphrase);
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
    while (head != NULL) 
    {
       if((int)difftime(current_time,head->timeout) >= DIAGSET_NODE_MAX_TIMEOUT_SECOND && head->diagTlv_next != NULL)
       {
            ESP_LOGW(LIBRARY_TAG,"Node:%s is timeout.\r\n",head->name);
            destroy_thread_diagnosticTlv_list(head->diagTlv_next);
            head->diagTlv_next = NULL;
       }
       head= head->next;
    }
}
esp_err_t update_thread_diagnosticTlv_set(thread_diagnosticTlv_set_t *set, char *name,
                                          thread_diagnosticTlv_list_t *list)
{
    thread_diagnosticTlv_set_t *head = set;
    if (head == NULL) {
        ESP_LOGW(LIBRARY_TAG, "diagnostic set is empty.");
        return ESP_OK;
    }

    keep_diagnosticTlv_node_live(set);

    while (head != NULL) {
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

cJSON *dailnosticTlv_set_convert2_json(thread_diagnosticTlv_set_t *set)
{
    cJSON *root = cJSON_CreateArray();
    cJSON *addrList = NULL;
    cJSON *tableList = NULL;
    char output[256];
    if (set == NULL)
        return NULL;
    thread_diagnosticTlv_set_t *head = set->next;
    while (head != NULL) {
        cJSON *child = cJSON_CreateObject();
        thread_diagnosticTlv_list_t *list = head->diagTlv_next;
        while (list != NULL) {
            switch (list->diagTlv->mType) {
            case OT_NETWORK_DIAGNOSTIC_TLV_EXT_ADDRESS:
                bytes_to_hexstring(list->diagTlv->mData.mExtAddress.m8, output, OT_EXT_ADDRESS_SIZE);
                cJSON_AddItemToObject(child, "ExtAddress", cJSON_CreateString(output));
                break;
            case OT_NETWORK_DIAGNOSTIC_TLV_SHORT_ADDRESS:
                cJSON_AddItemToObject(child, "Rloc16", cJSON_CreateNumber(list->diagTlv->mData.mAddr16));
                break;
            case OT_NETWORK_DIAGNOSTIC_TLV_MODE:
                cJSON_AddItemToObject(child, "Mode", Mode2Json(list->diagTlv->mData.mMode));
                break;
            case OT_NETWORK_DIAGNOSTIC_TLV_TIMEOUT:
                cJSON_AddItemToObject(child, "Timeout", cJSON_CreateNumber(list->diagTlv->mData.mTimeout));
                break;
            case OT_NETWORK_DIAGNOSTIC_TLV_CONNECTIVITY:
                cJSON_AddItemToObject(child, "Connectivity", Connectivity2Json(list->diagTlv->mData.mConnectivity));
                break;
            case OT_NETWORK_DIAGNOSTIC_TLV_ROUTE:
                cJSON_AddItemToObject(child, "Route", Route2Json(list->diagTlv->mData.mRoute));
                break;
            case OT_NETWORK_DIAGNOSTIC_TLV_LEADER_DATA:
                cJSON_AddItemToObject(child, "LeaderData", LeaderData2Json(list->diagTlv->mData.mLeaderData));
                break;
            case OT_NETWORK_DIAGNOSTIC_TLV_NETWORK_DATA:
                bytes_to_hexstring(list->diagTlv->mData.mNetworkData.m8, output,
                                   list->diagTlv->mData.mNetworkData.mCount);
                cJSON_AddItemToObject(child, "NetworkData", cJSON_CreateString(output));
                break;
            case OT_NETWORK_DIAGNOSTIC_TLV_IP6_ADDR_LIST:
                addrList = cJSON_CreateArray();
                for (uint16_t i = 0; i < list->diagTlv->mData.mIp6AddrList.mCount; ++i) {
                    cJSON_AddItemToArray(addrList, IpAddr2Json(list->diagTlv->mData.mIp6AddrList.mList[i]));
                }
                cJSON_AddItemToObject(child, "IP6AddressList", addrList);
                break;
            case OT_NETWORK_DIAGNOSTIC_TLV_MAC_COUNTERS:
                cJSON_AddItemToObject(child, "MACCounters", MacCounters2Json(list->diagTlv->mData.mMacCounters));
                break;
            case OT_NETWORK_DIAGNOSTIC_TLV_BATTERY_LEVEL:
                cJSON_AddItemToObject(child, "MACCounters", cJSON_CreateNumber(list->diagTlv->mData.mBatteryLevel));
                break;
            case OT_NETWORK_DIAGNOSTIC_TLV_SUPPLY_VOLTAGE:
                cJSON_AddItemToObject(child, "SupplyVoltage", cJSON_CreateNumber(list->diagTlv->mData.mSupplyVoltage));
                break;
            case OT_NETWORK_DIAGNOSTIC_TLV_CHILD_TABLE:
                tableList = cJSON_CreateArray();
                for (uint16_t i = 0; i < list->diagTlv->mData.mChildTable.mCount; ++i) {
                    cJSON_AddItemToArray(tableList, ChildTableEntry2Json(list->diagTlv->mData.mChildTable.mTable[i]));
                }
                cJSON_AddItemToObject(child, "ChildTable", tableList);
                break;
            case OT_NETWORK_DIAGNOSTIC_TLV_CHANNEL_PAGES:
                bytes_to_hexstring(list->diagTlv->mData.mChannelPages.m8, output,
                                   list->diagTlv->mData.mChannelPages.mCount);
                cJSON_AddItemToObject(child, "ChannelPages", cJSON_CreateString(output));
                break;
            case OT_NETWORK_DIAGNOSTIC_TLV_MAX_CHILD_TIMEOUT:
                cJSON_AddItemToObject(child, "MaxChildTimeout",
                                      cJSON_CreateNumber(list->diagTlv->mData.mMaxChildTimeout));
                break;
            default:
                break;
            }
            list = list->next;
        }
        if (head->diagTlv_next != NULL) /* avoid to add empty child. */
            cJSON_AddItemToArray(root, child);
        head = head->next;
    }
    return root;
}

cJSON *thread_node_struct_convert2_json(thread_node_informaiton_t *node)
{
    cJSON *root = cJSON_CreateObject();

    char format[64];
    cJSON_AddStringToObject(root, "network_name", node->network_name.m8);

    if (bytes_to_hexstring(node->extended_panid.m8, format, OT_EXT_PAN_ID_SIZE)) {
        ESP_LOGW(LIBRARY_TAG, "Fail to convert extended panid.");
        return root;
    }
    cJSON_AddStringToObject(root, "extended_panid", format);

    if (bytes_to_hexstring(node->extended_address.m8, format, OT_EXT_ADDRESS_SIZE)) {
        ESP_LOGW(LIBRARY_TAG, "Fail to convert extended address.");
        return root;
    }
    cJSON_AddStringToObject(root, "extended_address", format);

    otIp6AddressToString((const otIp6Address *)&node->rloc_address, format, OT_IP6_ADDRESS_STRING_SIZE);
    cJSON_AddStringToObject(root, "rloc_address", format);

    cJSON_AddItemToObject(root, "leader_data", LeaderData2Json(node->leader_data));

    cJSON_AddNumberToObject(root, "role", node->role);
    cJSON_AddNumberToObject(root, "rloc16", node->rloc16);
    cJSON_AddNumberToObject(root, "num_of_router", node->router_number);

    return root;
}
