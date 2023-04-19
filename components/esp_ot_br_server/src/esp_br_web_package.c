/*
 * SPDX-FileCopyrightText: 2022 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "esp_br_web_package.h"
#include "cJSON.h"
#include "esp_br_web_library.h"
#include "esp_check.h"
#include "esp_err.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_netif_ip_addr.h"
#include "esp_netif_net_stack.h"
#include "esp_openthread.h"
#include "esp_openthread_lock.h"
#include "malloc.h"
#include "sdkconfig.h"
#include "stdio.h"
#include "stdlib.h"
#include "string.h"
#include <assert.h>
#include <stdint.h>
#include "freertos/FreeRTOS.h"
#include "freertos/portmacro.h"
#include "freertos/semphr.h"
#include "openthread/border_router.h"
#include "openthread/dataset.h"
#include "openthread/dataset_ftd.h"
#include "openthread/error.h"
#include "openthread/instance.h"
#include "openthread/ip6.h"
#include "openthread/netdata.h"
#include "openthread/thread_ftd.h"
#define PACKAGE_TAG "web_package"

/*----------------------------------------------------------------------
                       server package
----------------------------------------------------------------------*/
/**
 * @brief The function is to check the received package whether is correct or not simply.
 *
 * @param[in] root is the json type of received package.
 * @return
 *      -   ESP_OK: valid received package
 *      -   ESP_FAIL: invalid package
 */
esp_err_t verify_ot_server_package(cJSON *root)
{
    // cJSON *temp = cJSON_GetObjectItem(root, "version");
    // ESP_RETURN_ON_FALSE(temp, ESP_FAIL, PACKAGE_TAG, "Invalid server package");
    // ESP_RETURN_ON_FALSE(!strcmp(temp->valuestring, WEB_PACKAGE_PACKAGE_VERSION_NUMBER), ESP_FAIL, PACKAGE_TAG,
    //                     "The version number of package is mismatch");
    return ESP_OK;
}

/*----------------------------------------------------------------------
                       server response message
----------------------------------------------------------------------*/
/**
 * @brief Enum the case of response to client's request
 */
typedef enum {
    RESPONSE_RESULT_SUCCESS,
    RESPONSE_RESULT_FAIL,
} repsonse_result_t;

cJSON *respond_package(cJSON *error, cJSON *result, cJSON *message)
{
    ESP_RETURN_ON_FALSE(error && result && message, NULL, PACKAGE_TAG, "Failed to pack response result");
    cJSON *root = cJSON_CreateObject();
    cJSON_AddItemToObject(root, "error", error);
    cJSON_AddItemToObject(root, "result", result);
    cJSON_AddItemToObject(root, "message", message);
    return root;
}

/**
 * @brief The functio is to encode @param msg to the json type of package.
 *
 * @param[in] res is an instance to indicate the state of received package .
 * @param[in] msg is astring indicate the content of package.
 * @return the cJSON type of the response package.
 */
static cJSON *encode_response_client_package(repsonse_result_t res, char *msg)
{
    web_data_package_t pg = {.version = WEB_PACKAGE_PACKAGE_VERSION_NUMBER, .content = NULL};
    cJSON *root = cJSON_CreateObject();
    cJSON_AddItemToObject(root, "version", cJSON_CreateString(pg.version));
    cJSON *content = cJSON_CreateObject();
    if (res == RESPONSE_RESULT_SUCCESS)
        cJSON_AddItemToObject(content, "success", cJSON_CreateString(msg));
    else
        cJSON_AddItemToObject(content, "fail", cJSON_CreateString(msg));
    cJSON_AddItemToObject(root, "content", content);
    return root;
}

/*----------------------------------------------------------------------
                       thread status
----------------------------------------------------------------------*/
static esp_err_t get_openthread_ipv6(otInstance *ins, thread_ipv6_status_t *ipv6)
{
    ESP_RETURN_ON_FALSE(ins && ipv6, ESP_FAIL, PACKAGE_TAG, "Invalid instance or ipv6 information");
    memcpy(&ipv6->link_local_address, otThreadGetLinkLocalIp6Address(ins),
           sizeof(otIp6Address));                                                           /* 1. linkLocalAddress */
    memcpy(&ipv6->routing_local_address, otThreadGetRloc(ins), sizeof(otIp6Address));       /* 2. routingLocalAddress */
    memcpy(&ipv6->mesh_local_address, otThreadGetMeshLocalEid(ins), sizeof(otIp6Address));  /* 3. meshLocalAddress */
    memcpy(&ipv6->mesh_local_prefix, otThreadGetMeshLocalPrefix(ins), sizeof(otIp6Prefix)); /* 4. meshLocalPrefix */

    return ESP_OK;
}

static esp_err_t get_openthread_network(otInstance *ins, thread_network_status_t *network)
{
    ESP_RETURN_ON_FALSE(ins && network, ESP_FAIL, PACKAGE_TAG, "Invalid instance or openthread network");
    char output[64] = "";
    sprintf(output, "%s", otThreadGetNetworkName(ins));
    ESP_RETURN_ON_FALSE((strlen(output) + 1) < sizeof(otNetworkName), ESP_FAIL, PACKAGE_TAG,
                        "Network name is too long");

    memcpy(&network->name, output, strlen(output) + 1);                               /* 1. name */
    network->panid = otLinkGetPanId(ins);                                             /* 2. PANID */
    network->partition_id = otThreadGetPartitionId(ins);                              /* 3. paritionID */
    memcpy(&network->xpanid, otThreadGetExtendedPanId(ins), sizeof(otExtendedPanId)); /* 4. XPANID */
    return ESP_OK;
}

static esp_err_t get_openthread_information(otInstance *ins, thread_information_status_t *ot_info)
{
    ESP_RETURN_ON_FALSE(ins && ot_info, ESP_FAIL, PACKAGE_TAG, "Invalid instance or openthread information");
    ot_info->version = otThreadGetVersion();       /* 1. version */
    ot_info->version_api = OPENTHREAD_API_VERSION; /* 2. version_api */
    ot_info->role = otThreadGetDeviceRole(ins);    /* 3. role */
    otThreadGetPskc(ins, &ot_info->PSKc);          /* 4. PSKc */
    return ESP_OK;
}

static esp_err_t get_openthread_rcp(otInstance *ins, thread_rcp_status_t *rcp)
{
    otError error = OT_ERROR_NONE;
    ESP_RETURN_ON_FALSE(ins && rcp, ESP_FAIL, PACKAGE_TAG, "Invalid instance or openthread rcp");
    char output[64] = "";
    rcp->channel = otLinkGetChannel(ins);                    /* 1. channel */
    error = otPlatRadioGetTransmitPower(ins, &rcp->txpower); /* 2. txPower */
    otLinkGetFactoryAssignedIeeeEui64(ins, &rcp->EUI64);     /* 3. eui */
    sprintf(output, "%s", otPlatRadioGetVersionString(ins)); /* 4. rcp Version */
    rcp->version = (char *)malloc(sizeof(output));
    if (rcp->version != NULL)
        memcpy(rcp->version, output, sizeof(output));
    else {
        ESP_LOGW(PACKAGE_TAG, "Failed to malloc memory for rcp version");
        return ESP_FAIL;
    }
    return !error ? ESP_OK : ESP_FAIL;
}

static esp_err_t get_openthread_wpan(otInstance *ins, thread_wpan_status_t *wpan)
{
    ESP_RETURN_ON_FALSE(ins && wpan, ESP_FAIL, PACKAGE_TAG, "Invalid instance or openthread wpan");
    const char *role = otThreadDeviceRoleToString(otThreadGetDeviceRole(ins));
    ESP_RETURN_ON_FALSE(ins && role, ESP_FAIL, PACKAGE_TAG, "Failed to get thread device role");
    if (!strcmp(role, "disabled")) {
        memcpy(wpan->service, WPAN_STATUS_OFFLINE, sizeof(WPAN_STATUS_OFFLINE));
    } else if (!strcmp(role, "detached")) {
        memcpy(wpan->service, WPAN_STATUS_ASSICIATING, sizeof(WPAN_STATUS_ASSICIATING));
    } else {
        memcpy(wpan->service, WPAN_STATUS_ASSOCIATED, sizeof(WPAN_STATUS_ASSOCIATED));
    }

    return ESP_OK;
}

/**
 * @brief The funciton is to get otbr status, which includes ipv6, network,node informatin,rcp and wpan.
 *
 * @param[in] thread_status is a pointer to record the status of openthread.
 * @return
 *          -   ESP_OK: succeed in getting ot status
 *          -   ESP_FAIL: fail to get ot status.
 * @note @param thread_status MUST be free after use.
 */
static esp_err_t get_openthread_status(openthread_status_t *thread_status)
{
    otInstance *ins = esp_openthread_get_instance(); /* get the api of openthread */
    ESP_RETURN_ON_FALSE(ins, ESP_FAIL, PACKAGE_TAG, "Failed to get openthread instance");

    /* get openthread border router information */
    ESP_RETURN_ON_ERROR(get_openthread_ipv6(ins, &thread_status->ipv6), PACKAGE_TAG,
                        "Failed to get status of ipv6"); /* ipv6 */
    ESP_RETURN_ON_ERROR(get_openthread_network(ins, &thread_status->network), PACKAGE_TAG,
                        "Failed to get status of network"); /* network */
    ESP_RETURN_ON_ERROR(get_openthread_information(ins, &thread_status->information), PACKAGE_TAG,
                        "Failed to get status of information"); /* ot information */
    ESP_RETURN_ON_ERROR(get_openthread_rcp(ins, &thread_status->rcp), PACKAGE_TAG,
                        "Failed to get status of rcp"); /* rcp */
    ESP_RETURN_ON_ERROR(get_openthread_wpan(ins, &thread_status->wpan), PACKAGE_TAG,
                        "Failed to get status of wpan"); /* wpan */

    ESP_LOGI(PACKAGE_TAG, "<==================== Thread Status =======================>");
    ESP_LOGI(PACKAGE_TAG, "OpenThread status collection completed");
    ESP_LOGI(PACKAGE_TAG, "<==========================================================>");

    return ESP_OK;
}

/**
 * @brief The function is to get openthread status and pack it to the json type.
 *
 * @return the cJSON type of openthread status.
 */
cJSON *obtain_thread_network_information()
{
    esp_err_t ret = ESP_OK;
    cJSON *error = NULL;
    cJSON *result = NULL;
    cJSON *message = NULL;

    openthread_status_t status;

    ESP_GOTO_ON_ERROR(get_openthread_status(&status), exit, PACKAGE_TAG, "Failed to get openthread status");
    result = ot_status_struct_convert2_json(&status); /* MUST be an object */

exit:
    free_ot_status(&status);
    error = cJSON_CreateNumber((uint32_t)ret);
    result = ret ? NULL : result;
    message = ret ? cJSON_CreateString("On Failure") : cJSON_CreateString("On success");
    return respond_package(error, result, message);
}

/**
 * @brief The function is to decode the thread status to the json style
 *
 * @param[in] package is the pointer of web_package instance
 * @return ESP_OK
 */
esp_err_t decode_thread_status_package(web_data_package_t *package)
{
    return ESP_OK;
}

/*----------------------------------------------------------------------
               scan thread available networks
----------------------------------------------------------------------*/
thread_network_list_t *g_networkList = NULL;
uint8_t g_networkList_count = 0;
SemaphoreHandle_t semaphore_discover_done = NULL;

/**
 * @brief The function is to build an available Thread networks list with @param result.
 *
 * @param[in] result represents a received IEEE 802.15.4 Beacon
 */
static void build_availableNetworks_list(otActiveScanResult *result)
{
    g_networkList_count++;
    thread_network_information_t network;

    network.id = g_networkList_count;
    memcpy(&network.network_name, &result->mNetworkName, sizeof(otNetworkName));
    memcpy(&network.extended_panid.m8, &result->mExtendedPanId.m8, sizeof(otExtendedPanId));
    network.panid = result->mPanId;
    memcpy(&network.extended_address.m8, &result->mExtAddress.m8, sizeof(otExtAddress));
    network.channel = result->mChannel;
    network.rssi = result->mRssi;
    network.lqi = result->mLqi;

    append_available_thread_networks_list(g_networkList, network);

    ESP_LOGI(PACKAGE_TAG, "<==================== Thread Discover ======================>");
    ESP_LOGI(PACKAGE_TAG, "Find available network");
    ESP_LOGI(PACKAGE_TAG, "ID: %d, Network Name: %s", network.id, network.network_name.m8);
    ESP_LOGI(PACKAGE_TAG, "<==========================================================>");
    return;
}

/**
 * @brief The function is to handle the returning result of @function of "otThreadDiscover()", exit or registor
 * @param[in] result   represents a received IEEE 802.15.4 Beacon
 * @param[in] context  NULL.
 */
static void handle_active_scan_event(otActiveScanResult *aResult, void *aContext)
{
    if ((aResult) == NULL) {
        xSemaphoreGive(semaphore_discover_done);
    } else {
        build_availableNetworks_list(aResult);
    }
}

/**
 * @brief The funciton is to call @function "otThreadDiscover()" to get openthread available networks.

 * @return
 *      -   OT_ERROR_NONE           Successfully started a Thread Discovery Scan.
 *      -   OT_ERROR_INVALID_STATE  The IPv6 interface is not enabled (netif is not up).
 *      -   OT_ERROR_NO_BUFS        Could not allocate message for Discovery Request.
 *      -   OT_ERROR_BUSY           Thread Discovery Scan is already in progress.
 */
otError get_openthread_available_networks(void)
{
    otError ret = OT_ERROR_NONE;
    uint32_t scanChannels = 0;
    esp_openthread_lock_acquire(portMAX_DELAY);
    ESP_GOTO_ON_FALSE(OT_ERROR_NONE ==
                          (ret = otThreadDiscover(esp_openthread_get_instance(), scanChannels, OT_PANID_BROADCAST,
                                                  false, false, &handle_active_scan_event, NULL)),
                      ret, exit, PACKAGE_TAG, "Failed to discover network");
exit:
    esp_openthread_lock_release();
    return ret;
}

void get_available_networklist_info(thread_network_list_t *list, uint8_t *count)
{
    ESP_RETURN_ON_FALSE(!list, , PACKAGE_TAG, "Failed to get networklist information");
    if (g_networkList) {
        list = g_networkList;
        *count = g_networkList_count;
    } else {
        list = NULL;
        *count = 0;
    }
}
/**
 * @brief The function is to pack the Thread networks list to the json style,
 *        which callback @function "otThreadDiscover()" to get the result of discovering available networks.
 *        and build a list of available Thread networks.
 *
 * @return the cJSON type of the available Thread networks
 */
cJSON *scan_available_openthread_networks()
{
    esp_err_t ret = ESP_OK;
    cJSON *error = NULL;
    cJSON *result = NULL;
    cJSON *message = NULL;
    cJSON *networks = cJSON_CreateArray();

    destroy_available_thread_networks_list(g_networkList);

    g_networkList = (thread_network_list_t *)malloc(sizeof(thread_network_list_t));
    g_networkList_count = 0;

    init_available_thread_networks_list(g_networkList);

    if (!semaphore_discover_done)
        semaphore_discover_done = xSemaphoreCreateBinary(); /* create a binary semaphore */
    ESP_GOTO_ON_FALSE(!get_openthread_available_networks(), ESP_FAIL, exit, PACKAGE_TAG,
                      "Failed to get thread network list");
    xSemaphoreTake(semaphore_discover_done, portMAX_DELAY); /* wait for scanning to be over */

    ESP_GOTO_ON_FALSE(g_networkList, ESP_ERR_INVALID_ARG, exit, PACKAGE_TAG, "Invalid network list");

    thread_network_list_t *head = g_networkList->next; /* skip head node */

    while (head != NULL) {
        cJSON *node = network_struct_convert2_json(head->network);
        cJSON_AddItemToArray(networks, node);
        head = head->next;
    }

exit:
    error = cJSON_CreateNumber((uint32_t)ret);
    result = ret ? NULL : networks;
    message = ret ? cJSON_CreateString("Failed to scan network") : cJSON_CreateString("Scan success");
    return respond_package(error, result, message);
}

/*----------------------------------------------------------------------
                       form thread network
----------------------------------------------------------------------*/
/**
 * @brief The function to add the bits field for prefix, which is without it
 *
 * @param[in] prefix is the value entered.
 */
void add_prefix_field(char *prefix)
{
    if (prefix == NULL || strstr(prefix, "/"))
        return;
    strcat(prefix, "/64");
    return;
}

/**
 * @brief The function to check the network's parameter, create new network, config network and start it
 *
 * @param[in] content is a cJSON pointer points an api of 'form' agreement package's content
 * @return the cSJON type about @param content
 */
cJSON *form_openthread_network(cJSON *content)
{
    thread_network_form_param_t param = form_param_json_convert2_struct(content);
    esp_err_t ret = ESP_OK;
    cJSON *error = NULL;
    cJSON *result = NULL;
    cJSON *message = NULL;
    if (param.check != FORM_ERROR_NONE) {
        switch (param.check) {
        case FORM_ERROR_TYPE:
            ESP_LOGW(PACKAGE_TAG, "Package type error");
            message = cJSON_CreateString("Package type error");
            break;
        case FORM_ERROR_NETWORK_NAME:
            ESP_LOGW(PACKAGE_TAG, "Network Name is invalid");
            message = cJSON_CreateString("Network Name is invalid");
            break;
        case FORM_ERROR_NETWORK_CHANNEL:
            ESP_LOGW(PACKAGE_TAG, "Channel range is from 11 to 26");
            message = cJSON_CreateString("Channel range is from 11 to 26");
            break;
        case FORM_ERROR_NETWORK_PANID:
            ESP_LOGW(PACKAGE_TAG, "PANID requries to be preceded by \"0x\"");
            message = cJSON_CreateString("PANID requries to be preceded by \"0x\"");
            break;
        case FORM_ERROR_NETWORK_EXTPANID:
            ESP_LOGW(PACKAGE_TAG, "Extended PANID requires 16 valid bytes");
            message = cJSON_CreateString("Extended PANID requires 16 valid bytes");
            break;
        case FORM_ERROR_NETWORK_KEY:
            ESP_LOGW(PACKAGE_TAG, "Network Key requires 32 valid bytes");
            message = cJSON_CreateString("Network Key requires 32 valid bytes");
            break;
        default:
            ESP_LOGW(PACKAGE_TAG, "None");
            message = cJSON_CreateString("None");
            break;
        }
        error = cJSON_CreateNumber((uint32_t)ESP_FAIL);
        result = cJSON_CreateString("failed");
        return respond_package(error, result, message);
    }

    otInstance *ins = esp_openthread_get_instance();
    otOperationalDataset dataset;
    add_prefix_field(param.on_mesh_prefix);

    esp_openthread_lock_acquire(portMAX_DELAY);
    ret = ESP_FAIL;
    if (otThreadSetEnabled(ins, false)) /* thread stop */
    {
        ESP_LOGW(PACKAGE_TAG, "Failed to stop Thread");
        message = cJSON_CreateString("Failed to stop Thread");
        goto exit;
    } else {
        ESP_LOGI(PACKAGE_TAG, "thread stop");
    }

    if (otIp6SetEnabled(ins, false)) /* ifconfig down */
    {
        ESP_LOGW(PACKAGE_TAG, "Failed to execute config down");
        message = cJSON_CreateString("Failed to execute config down");
        goto exit;
    } else {
        ESP_LOGI(PACKAGE_TAG, "ifconfig down");
    }

    if (otDatasetCreateNewNetwork(ins, &dataset)) /* create active network */
    {
        ESP_LOGW(PACKAGE_TAG, "Failed to create new network");
        message = cJSON_CreateString("Failed to create network");
        goto exit;
    } else {
        dataset.mNetworkName = param.network_name;
        dataset.mNetworkKey = param.key;
        dataset.mChannel = param.channel;
        dataset.mExtendedPanId = param.extended_panid;
        dataset.mPanId = param.panid;
        ESP_LOGI(PACKAGE_TAG, "create new network");
    }

    if (otDatasetSetActive(ins, &dataset)) /* form active dataset */
    {
        ESP_LOGW(PACKAGE_TAG, "Failed to set active dataset");
        message = cJSON_CreateString("Failed to active dataset");
        goto exit;
    } else {
        ESP_LOGI(PACKAGE_TAG, "active dataset");
    }

    if (otIp6SetEnabled(ins, true)) /* ifconfig up */
    {
        ESP_LOGW(PACKAGE_TAG, "Failed to execute ifconfig up");
        message = cJSON_CreateString("Failed to execute ifconfig up");
        goto exit;
    } else {
        ESP_LOGI(PACKAGE_TAG, "ifconfig up");
    }

    if (otThreadSetEnabled(ins, true)) /* thread start */
    {
        ESP_LOGW(PACKAGE_TAG, "Failed to start thread");
        message = cJSON_CreateString("Failed to start thread");
        goto exit;
    } else {
        ESP_LOGI(PACKAGE_TAG, "thread start");
    }

    ESP_LOGI(PACKAGE_TAG, "<==================== Thread Form ======================>");
    ESP_LOGD(PACKAGE_TAG, "NetWorkName: %s", param.network_name.m8);
    ESP_LOGD(PACKAGE_TAG, "Prefix: %s", param.on_mesh_prefix);
    ESP_LOGD(PACKAGE_TAG, "Panid: 0x%hx", param.panid);
    ESP_LOGD(PACKAGE_TAG, "Channel: %d", param.channel);
    ESP_LOGD(PACKAGE_TAG, "Default route: %d", param.default_route);
    ESP_LOGI(PACKAGE_TAG, "Form network successfully"); /* form successfully */
    ESP_LOGI(PACKAGE_TAG, "<==========================================================>");
    ret = ESP_OK;
    message = cJSON_CreateString("Form network successfully");

    free_network_form_param(&param);
exit:
    esp_openthread_lock_release();
    error = cJSON_CreateNumber((uint32_t)ret);
    result = ret ? cJSON_CreateString("failed") : cJSON_CreateString("successful");
    message = ret ? cJSON_CreateString("Form Network: Failure") : cJSON_CreateString("Form network: Successfully");
    return respond_package(error, result, message);
}

cJSON *thread_network_add_on_mesh_prefix(cJSON *content)
{
    cJSON *add_prefix = cJSON_GetObjectItem(content, "add_prefix");
    cJSON *ret = NULL;
    cJSON *temp = NULL;

    char *on_mesh_prefix = NULL;
    if (!(add_prefix)) {
        ret = encode_response_client_package(RESPONSE_RESULT_FAIL, "Package type error");
        return ret;
    }

    if ((temp = cJSON_GetObjectItem(add_prefix, "on_mesh_prefix"))) {
        on_mesh_prefix = (char *)malloc(strlen(temp->valuestring) + 5);
        memcpy(on_mesh_prefix, temp->valuestring, strlen(temp->valuestring) + 1);
    }

    add_prefix_field(on_mesh_prefix); /* the prefix need to point the length of field */

    ESP_LOGI(PACKAGE_TAG, "<================= Add Thread Prefix ======================>");
    ESP_LOGD(PACKAGE_TAG, "On mesh prefix: %s", on_mesh_prefix);
    ESP_LOGI(PACKAGE_TAG, "Add mesh prefix successful"); /* successfully */
    ESP_LOGI(PACKAGE_TAG, "<==========================================================>");
    ret = encode_response_client_package(RESPONSE_RESULT_SUCCESS, "Add mesh prefix successful");

    free(on_mesh_prefix);
    return ret;
}

cJSON *thread_network_delete_on_mesh_prefix(cJSON *content)
{
    cJSON *delete_prefix = cJSON_GetObjectItem(content, "delete_prefix");
    cJSON *ret = NULL;
    cJSON *temp = NULL;

    char *on_mesh_prefix = NULL;
    if (!(delete_prefix)) {
        ret = encode_response_client_package(RESPONSE_RESULT_FAIL, "Package type is error");
        return ret;
    }

    if ((temp = cJSON_GetObjectItem(delete_prefix, "on_mesh_prefix"))) {
        on_mesh_prefix = (char *)malloc(strlen(temp->valuestring) + 1);
        memcpy(on_mesh_prefix, temp->valuestring, strlen(temp->valuestring) + 1);
    }

    add_prefix_field(on_mesh_prefix); /* the prefix need to point the length of field */

    ESP_LOGI(PACKAGE_TAG, "<================= Delete Thread Prefix ======================>");
    ESP_LOGD(PACKAGE_TAG, "On mesh prefix: %s", on_mesh_prefix);
    ESP_LOGI(PACKAGE_TAG, "Delete mesh prefix successful"); /* successfully */
    ESP_LOGI(PACKAGE_TAG, "<==========================================================>");
    ret = encode_response_client_package(RESPONSE_RESULT_SUCCESS, "Delete mesh prefix successful");

    free(on_mesh_prefix);
    return ret;
}

/*----------------------------------------------------------------------
                       form thread network
----------------------------------------------------------------------*/
static otError s_join_state = OT_ERROR_NONE;
static void handle_join_network(otError error, void *context)
{
    s_join_state = error;
    switch (error) {
    case OT_ERROR_NONE:
        ESP_LOGI(PACKAGE_TAG, "Join success");
        break;

    default:
        ESP_LOGI(PACKAGE_TAG, "Join failed [%s]", otThreadErrorToString(error));
        break;
    }
}

esp_err_t parse_ot_prefix_from_string(char *string, otIp6Prefix *prefix)
{
    ESP_RETURN_ON_FALSE(string, ESP_ERR_INVALID_ARG, PACKAGE_TAG, "Invaild string[NULL]");
    char *pos = strstr(string, "/");
    ESP_RETURN_ON_FALSE(pos, ESP_ERR_INVALID_ARG, PACKAGE_TAG, "Failed to convert string[%s] to prefix", string);
    prefix->mLength = atoi(pos + 1);
    *pos = '\0';
    ESP_RETURN_ON_FALSE(!otIp6AddressFromString(string, &prefix->mPrefix), ESP_FAIL, PACKAGE_TAG,
                        "Failed to get prefix from string[%s]", string);

    return ESP_OK;
}

cJSON *join_openthread_network(thread_network_join_param_t param)
{
    /* factory reset */
    // otInstanceFactoryReset(esp_openthread_get_instance());

    /* join active dataset */
    esp_err_t ret = ESP_OK;
    thread_network_list_t *list = g_networkList;
    uint8_t count = g_networkList_count;
    otInstance *ins = esp_openthread_get_instance();
    otOperationalDataset dataset;
    otBorderRouterConfig config;
    cJSON *error = NULL;
    cJSON *result = NULL;
    cJSON *message = NULL;
    char prefix_str[OT_IP6_ADDRESS_STRING_SIZE];

    if (!memcmp(param.credentialType, ESP_CREDENTIAL_TYPE_NETWORK_KEY, sizeof(ESP_CREDENTIAL_TYPE_NETWORK_KEY))) {
        ESP_GOTO_ON_FALSE(list && count, ESP_FAIL, exit, PACKAGE_TAG, "The available networklist is empty");
        ESP_GOTO_ON_FALSE(param.index <= count, ESP_FAIL, exit, PACKAGE_TAG, "The joined network index[%d] is invalid",
                          param.index);
        while (list) {
            if (list->network->id == param.index)
                break;
            list = list->next;
        }

        ESP_GOTO_ON_FALSE(list, ESP_FAIL, exit, PACKAGE_TAG, "Cannot to find network");

        esp_openthread_lock_acquire(portMAX_DELAY);

        ESP_GOTO_ON_FALSE(!otIp6SetEnabled(ins, false), ESP_FAIL, exit, PACKAGE_TAG, "Failed to set ifconfig down");
        ESP_GOTO_ON_FALSE(!otDatasetCreateNewNetwork(ins, &dataset), ESP_FAIL, exit, PACKAGE_TAG,
                          "Failed to create new network");

        dataset.mChannel = list->network->channel;
        dataset.mPanId = list->network->panid;
        dataset.mNetworkKey = param.networkKey;

        ESP_GOTO_ON_FALSE(!otDatasetSetActive(ins, &dataset), ESP_FAIL, exit, PACKAGE_TAG, "Failed to active dataset");
        ESP_GOTO_ON_FALSE(!otIp6SetEnabled(ins, true), ESP_FAIL, exit, PACKAGE_TAG, "Failed to set ifconfig up");
    } else if ((!memcmp(param.credentialType, ESP_CREDENTIAL_TYPE_PSKD, sizeof(ESP_CREDENTIAL_TYPE_PSKD)))) {
        ESP_GOTO_ON_FALSE(!otIp6SetEnabled(ins, false), ESP_FAIL, exit, PACKAGE_TAG, "Failed to set ifconfig down");
        ESP_GOTO_ON_FALSE(!otIp6SetEnabled(ins, true), ESP_FAIL, exit, PACKAGE_TAG, "Failed to set ifconfig up");

        s_join_state = OT_ERROR_GENERIC;
        ESP_GOTO_ON_FALSE(!otJoinerStart(ins, param.pskd, NULL, "openthread-esp32", CONFIG_IDF_TARGET,
                                         "a17d2505a0-091f68ed7", NULL, &handle_join_network, NULL),
                          ESP_FAIL, exit, PACKAGE_TAG, "Failed to start joiner");

        vTaskDelay(pdMS_TO_TICKS(2000));
        ESP_GOTO_ON_ERROR(s_join_state, exit, PACKAGE_TAG, "Failed to join network");
    } else {
        return NULL;
    }
    ESP_GOTO_ON_FALSE(!otThreadSetEnabled(ins, true), ESP_FAIL, exit, PACKAGE_TAG, "Failed to thread start");

    memset(&config, 0x00, sizeof(otBorderRouterConfig));
    config.mPreferred = true;
    config.mSlaac = true;
    config.mStable = true;
    config.mOnMesh = true;
    config.mDefaultRoute = (bool)param.defaultRoute;

    ESP_GOTO_ON_ERROR(parse_ot_prefix_from_string(param.prefix, &config.mPrefix), exit, PACKAGE_TAG,
                      "Failed to parse prefix");

    otIp6AddressToString(&config.mPrefix.mPrefix, prefix_str, OT_IP6_ADDRESS_STRING_SIZE);
    ESP_LOGW(PACKAGE_TAG, "Add on mesh prefix: %s/%d", prefix_str, config.mPrefix.mLength);

    ESP_GOTO_ON_FALSE(!otBorderRouterAddOnMeshPrefix(ins, &config), ESP_FAIL, exit, PACKAGE_TAG,
                      "Failed to add mesh prefix");

exit:
    esp_openthread_lock_release();
    error = cJSON_CreateNumber((uint32_t)ret);
    result = ret ? cJSON_CreateString("On failure") : cJSON_CreateString("On success");
    message = ret ? cJSON_CreateString("Failed to join network") : cJSON_CreateString("Join success");
    return respond_package(error, result, message);
}
