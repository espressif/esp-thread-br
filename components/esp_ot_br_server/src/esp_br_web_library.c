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
 * @note return example as follows:
 * {
      "ipv6": {
        "link_local_address":	 "fe80:0:0:0:78a1:d169:3527:868e",
        "routing_local_address": "fdee:c9fa:497b:93f4:0:ff:fe00:c000",
        "mesh_local_address":	 "fdee:c9fa:497b:93f4:72c:703b:d2d5:f53b",
        "mesh_local_prefix":	 "fdee:c9fa:497b:93f4::/64"

        },
      "network":{
         "name": 			"OpenThread-b91e",
         "panid": 			"0xb91e",
         "partition_id": 	"337494241",
         "xpanid":		    "487f:73e0::/25"
        },
      "information":{
          "version":     	"3",
          "version_api":  	"292",
          "role":           "leader",
          "PSKc": 			"2226:bea9:8819:102e:bac2:4b16:776b:3189"
        },
      "rcp":{
            "channel":      "23",
            "EUI64":        "84f7:3a0:65:7a14:7f2a:840:7cc6:fd3f",
            "txpower":      "127",
            "version":      "openthread-esp32/20f5e180ee-; esp32h2;  2022-0W (1262285) OPENTHREAD: Dropping unsupported
 mldv2 record of type 6 6-14 06:24:58 UTC"
        },
      "wpan": {
            "service":      "associated"
            }
        }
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
    otIp6AddressToString((const otIp6Address *)&status->information.PSKc, address, OT_IP6_ADDRESS_STRING_SIZE);
    cJSON_AddStringToObject(root, "OpenThread:PSKc", address);

    sprintf(format, "%d", status->rcp.channel);
    cJSON_AddStringToObject(root, "RCP:Channel", format);
    sprintf(format, "%02x:%02x:%02x:%02x:%02x:%02x:%02x:%02x", status->rcp.EUI64.m8[7], status->rcp.EUI64.m8[6],
            status->rcp.EUI64.m8[5], status->rcp.EUI64.m8[4], status->rcp.EUI64.m8[3], status->rcp.EUI64.m8[2],
            status->rcp.EUI64.m8[1], status->rcp.EUI64.m8[0]);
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
    if (status->rcp.version != NULL)
        free(status->rcp.version);
}

/*----------------------------------------------------------------------
                       Scan Thread netWork
-----------------------------------------------------------------------*/
/**
 * @brief The function is to convert the struct of openthread availabel network to json type
 *
 * @param[in] network is a pointer points to the address of a availabel network's instance
 * @return thread_avai_network_t struct for @param root
 * @note return example as follows:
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
 *  @note input example as follows:
 *   {
 *          "networkName":  "OpenThread-0x99",
 *           "networkKey":   "00112233445566778899aabbccddeeff",
 *           "panId":        "0x1234",
 *           "channel":      "15",
 *           "extPanId":     "1111111122222222",
 *           "passphrase":   "j01Nme",
 *           "prefix":       "fd11:22::",
 *           "defaultRoute": "on"
 *   }
 * @return the struct of thread network form parameter
 */
thread_network_form_param_t form_param_json_convert2_struct(cJSON *content)
{
    thread_network_form_param_t param;
    param.check = FORM_ERROR_NONE;
    cJSON *form = content;
    if (!(form)) {
        param.check = FORM_ERROR_TYPE;
        return param;
    }

    cJSON *temp = cJSON_GetObjectItem(form, "networkName");
    if (!(temp) || strlen(temp->valuestring) > sizeof(otNetworkName)) {
        param.check = FORM_ERROR_NETWORK_NAME;
        return param;
    } else {
        memcpy(param.network_name.m8, temp->valuestring,
               sizeof(otNetworkName) < strlen(temp->valuestring) + 1 ? sizeof(otNetworkName)
                                                                     : strlen(temp->valuestring) + 1);
    }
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

    if (!(temp = cJSON_GetObjectItem(form, "panId")) || sscanf(temp->valuestring, "0x%hx", &param.panid) != 1) {
        param.check = FORM_ERROR_NETWORK_PANID;
        return param;
    }

    if (!(temp = cJSON_GetObjectItem(form, "extPanId")) || strlen(temp->valuestring) != OT_EXT_PAN_ID_SIZE * 2 ||
        string_to_hex(temp->valuestring, param.extended_panid.m8, OT_EXT_PAN_ID_SIZE)) {
        param.check = FORM_ERROR_NETWORK_EXTPANID;
        return param;
    }

    if ((temp = cJSON_GetObjectItem(form, "prefix"))) {
        param.on_mesh_prefix = (char *)malloc(strlen(temp->valuestring) + 5);
        memcpy(param.on_mesh_prefix, temp->valuestring, strlen(temp->valuestring) + 1);
    }

    if (!(temp = cJSON_GetObjectItem(form, "networkKey")) || strlen(temp->valuestring) != OT_NETWORK_KEY_SIZE * 2 ||
        string_to_hex(temp->valuestring, param.key.m8, OT_NETWORK_KEY_SIZE)) {
        param.check = FORM_ERROR_NETWORK_KEY;
        return param;
    }

    if ((temp = cJSON_GetObjectItem(form, "passphrase"))) {
        param.passphrase = (char *)malloc(strlen(temp->valuestring) + 1);
        memcpy(param.passphrase, temp->valuestring, strlen(temp->valuestring) + 1);
    }

    temp = cJSON_GetObjectItem(form, "defaultRoute");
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
                       Join Thread netWork
-----------------------------------------------------------------------*/
esp_err_t join_param_json_convert2_struct(cJSON *content, thread_network_join_param_t *param)
{
    cJSON *join = content;
    cJSON *temp = cJSON_GetObjectItem(join, "index");
    if ((temp) && temp->valueint >= 0) {
        param->index = temp->valueint;
    } else {
        return ESP_ERR_INVALID_ARG;
    }

    temp = cJSON_GetObjectItem(join, "credentialType");
    if (temp && temp->valuestring && strlen(temp->valuestring) < sizeof(param->credentialType)) {
        memcpy(param->credentialType, temp->valuestring, strlen(temp->valuestring) + 1);
    } else {
        return ESP_ERR_INVALID_ARG;
    }

    temp = cJSON_GetObjectItem(join, "networkKey");
    if (temp && temp->valuestring && strlen(temp->valuestring) == OT_NETWORK_KEY_SIZE * 2) {
        string_to_hex(temp->valuestring, param->networkKey.m8, OT_NETWORK_KEY_SIZE);
    } else {
        return ESP_ERR_INVALID_ARG;
    }

    temp = cJSON_GetObjectItem(join, "pskd");
    if (temp && temp->valuestring) {
        param->pskd = malloc(strlen(temp->valuestring) + 1);
        memcpy(param->pskd, temp->valuestring, strlen(temp->valuestring) + 1);
    } else {
        return ESP_ERR_INVALID_ARG;
    }

    temp = cJSON_GetObjectItem(join, "prefix");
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

    temp = cJSON_GetObjectItem(join, "defaultRoute");
    if (temp && temp->type != cJSON_NULL && temp->valueint)
        param->defaultRoute = true;
    else
        param->defaultRoute = false;
    return ESP_OK;
}

void free_network_join_param(thread_network_join_param_t *param)
{
    free(param->prefix);
    free(param->pskd);
}