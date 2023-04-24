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
#include "openthread/commissioner.h"
#include "openthread/dataset.h"
#include "openthread/dataset_ftd.h"
#include "openthread/error.h"
#include "openthread/instance.h"
#include "openthread/ip6.h"
#include "openthread/netdata.h"
#include "openthread/server.h"
#include "openthread/thread_ftd.h"

#define PACKAGE_TAG "web_package"

/*----------------------------------------------------------------------
                    response message
----------------------------------------------------------------------*/

/**
 * @brief The functio is to encode @param msg to the json type of package.
 *
 * @param[in] res is an instance to indicate the state of received package .
 * @param[in] msg is astring indicate the content of package.
 * @return the cJSON type of the response package.
 */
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
 * @brief The function to add the bits field for prefix, which is without it
 *
 * @param[in] prefix is the value entered.
 */
static void add_prefix_field(char *prefix)
{
    if (prefix == NULL || strstr(prefix, "/"))
        return;
    strcat(prefix, "/64");
    return;
}

static esp_err_t parse_ipv6_prefix_from_string(char *string, otIp6Prefix *prefix)
{
    ESP_RETURN_ON_FALSE(string, ESP_ERR_INVALID_ARG, PACKAGE_TAG, "Invaild string[NULL]");
    add_prefix_field(string);
    char *pos = strstr(string, "/");
    ESP_RETURN_ON_FALSE(pos, ESP_ERR_INVALID_ARG, PACKAGE_TAG, "Failed to convert string[%s] to prefix", string);
    prefix->mLength = atoi(pos + 1);
    *pos = '\0';
    ESP_RETURN_ON_FALSE(!otIp6AddressFromString(string, &prefix->mPrefix), ESP_FAIL, PACKAGE_TAG,
                        "Failed to get prefix from string[%s]", string);

    return ESP_OK;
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
    rcp->channel = otLinkGetChannel(ins);                    /* 1. channel */
    error = otPlatRadioGetTransmitPower(ins, &rcp->txpower); /* 2. txPower */
    otLinkGetFactoryAssignedIeeeEui64(ins, &rcp->EUI64);     /* 3. eui */
    rcp->version = (char *)otPlatRadioGetVersionString(ins); /* 4. rcp Version */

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
    otError ret = OT_ERROR_NONE;
    cJSON *error = NULL;
    cJSON *result = NULL;
    cJSON *message = NULL;

    openthread_status_t status;

    ESP_GOTO_ON_FALSE(!get_openthread_status(&status), OT_ERROR_FAILED, exit, PACKAGE_TAG,
                      "Failed to get openthread status");
    result = ot_status_struct_convert2_json(&status); /* status MUST be an object */

exit:
    free_ot_status(&status);
    error = cJSON_CreateNumber((uint32_t)ret);
    result = ret ? cJSON_CreateString("failed") : result;
    message = ret ? cJSON_CreateString("Get Properties: Failure") : cJSON_CreateString("Get Properties: Success");
    return respond_package(error, result, message);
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

/**
 * @brief The function is to pack the Thread networks list to the json style,
 *        which callback @function "otThreadDiscover()" to get the result of discovering available networks.
 *        and build a list of available Thread networks.
 *
 * @return the cJSON type of the available Thread networks
 */
cJSON *scan_available_openthread_networks()
{
    otError ret = OT_ERROR_NONE;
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
    ESP_GOTO_ON_FALSE(!get_openthread_available_networks(), OT_ERROR_FAILED, exit, PACKAGE_TAG,
                      "Failed to get thread network list");
    xSemaphoreTake(semaphore_discover_done, portMAX_DELAY); /* wait for scanning to be over */

    ESP_GOTO_ON_FALSE(g_networkList, OT_ERROR_INVALID_ARGS, exit, PACKAGE_TAG, "Invalid network list");

    thread_network_list_t *head = g_networkList->next; /* skip head node */

    while (head != NULL) {
        cJSON *node = network_struct_convert2_json(head->network);
        cJSON_AddItemToArray(networks, node);
        head = head->next;
    }

exit:
    error = cJSON_CreateNumber((uint32_t)ret);
    result = ret ? cJSON_CreateString("failed") : networks;
    message = ret ? cJSON_CreateString("Available Network: Failure") : cJSON_CreateString("Available Network: Success");
    return respond_package(error, result, message);
}

/*----------------------------------------------------------------------
                       form thread network
----------------------------------------------------------------------*/
/**
 * @brief The function to check the network's parameter, create new network, config network and start it
 *
 * @param[in] root is a cJSON pointer points an api of 'form' agreement package's content
 * @return the cSJON type about @param root
 */
cJSON *form_openthread_network(const thread_network_form_param_t *param)
{
    otError ret = OT_ERROR_NONE;
    cJSON *error = NULL;
    cJSON *result = NULL;
    cJSON *message = NULL;

    if (param->check != FORM_ERROR_NONE) {
        switch (param->check) {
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
        error = cJSON_CreateNumber((uint32_t)OT_ERROR_FAILED);
        result = cJSON_CreateString("failed");
        return respond_package(error, result, message);
    }

    otInstance *ins = esp_openthread_get_instance();
    otOperationalDataset dataset;
    add_prefix_field(param->on_mesh_prefix);

    esp_openthread_lock_acquire(portMAX_DELAY);
    ret = OT_ERROR_FAILED;
    ERROR_EXIT(otThreadSetEnabled(ins, false), exit, PACKAGE_TAG, "Failed to stop Thread");
    ESP_LOGI(PACKAGE_TAG, "thread stop");

    ERROR_EXIT(otIp6SetEnabled(ins, false), exit, PACKAGE_TAG, "Failed to execute config down");
    ESP_LOGI(PACKAGE_TAG, "ifconfig down");

    ERROR_EXIT(otDatasetCreateNewNetwork(ins, &dataset), exit, PACKAGE_TAG, "Failed to create new network");
    dataset.mNetworkName = param->network_name;
    dataset.mNetworkKey = param->key;
    dataset.mChannel = param->channel;
    dataset.mExtendedPanId = param->extended_panid;
    dataset.mPanId = param->panid;
    ESP_LOGI(PACKAGE_TAG, "dataset init new");

    ERROR_EXIT(otDatasetSetActive(ins, &dataset), exit, PACKAGE_TAG, "Failed to set active dataset");
    ESP_LOGI(PACKAGE_TAG, "dataset submit active");

    ERROR_EXIT(otIp6SetEnabled(ins, true), exit, PACKAGE_TAG, "Failed to execute ifconfig up");
    ESP_LOGI(PACKAGE_TAG, "ifconfig up");

    ERROR_EXIT(otThreadSetEnabled(ins, true), exit, PACKAGE_TAG, "Failed to start thread");
    ESP_LOGI(PACKAGE_TAG, "thread start");

    ret = OT_ERROR_NONE;
    ESP_LOGI(PACKAGE_TAG, "<==================== Thread Form ======================>");
    ESP_LOGD(PACKAGE_TAG, "NetWorkName: %s", param->network_name.m8);
    ESP_LOGD(PACKAGE_TAG, "Prefix: %s", param->on_mesh_prefix);
    ESP_LOGD(PACKAGE_TAG, "Panid: 0x%hx", param->panid);
    ESP_LOGD(PACKAGE_TAG, "Channel: %d", param->channel);
    ESP_LOGD(PACKAGE_TAG, "Default route: %d", param->default_route);
    ESP_LOGI(PACKAGE_TAG, "Form network successfully"); /* form successfully */
    ESP_LOGI(PACKAGE_TAG, "<==========================================================>");

exit:
    esp_openthread_lock_release();
    error = cJSON_CreateNumber((uint32_t)ret);
    result = ret ? cJSON_CreateString("failed") : cJSON_CreateString("successful");
    message = ret ? cJSON_CreateString("Form Network: Failure") : cJSON_CreateString("Form Network: Success");
    return respond_package(error, result, message);
}

/*----------------------------------------------------------------------
                       join thread network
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

esp_err_t network_prefix_add(otBorderRouterConfig *config)
{
    char prefix_str[OT_IP6_ADDRESS_STRING_SIZE];
    otIp6AddressToString(&config->mPrefix.mPrefix, prefix_str, OT_IP6_ADDRESS_STRING_SIZE);
    ESP_LOGW(PACKAGE_TAG, "Add on mesh prefix: %s/%d", prefix_str, config->mPrefix.mLength);

    ESP_RETURN_ON_FALSE(!otBorderRouterAddOnMeshPrefix(esp_openthread_get_instance(), config), ESP_FAIL, PACKAGE_TAG,
                        "Failed to add mesh prefix");
    return ESP_OK;
}

cJSON *join_openthread_network(const thread_network_join_param_t *param)
{
    /* factory reset */
    // otInstanceFactoryReset(esp_openthread_get_instance());

    /* join active dataset */
    otError ret = OT_ERROR_NONE;
    thread_network_list_t *list = g_networkList;
    uint8_t count = g_networkList_count;
    otInstance *ins = esp_openthread_get_instance();
    otOperationalDataset dataset;
    otBorderRouterConfig config;

    if (!memcmp(param->credentialType, ESP_CREDENTIAL_TYPE_NETWORK_KEY, sizeof(ESP_CREDENTIAL_TYPE_NETWORK_KEY))) {
        FALSE_RETURN(list && count, OT_ERROR_INVALID_ARGS, PACKAGE_TAG,
                     "Try against after scanning the available network");
        FALSE_RETURN(param->index <= count, OT_ERROR_INVALID_ARGS, PACKAGE_TAG,
                     "The joined network index[%d] is invalid", param->index);
        while (list) {
            if (list->network->id == param->index)
                break;
            list = list->next;
        }

        FALSE_RETURN(list, OT_ERROR_INVALID_STATE, PACKAGE_TAG, "Cannot find network");

        esp_openthread_lock_acquire(portMAX_DELAY);

        ERROR_EXIT(otIp6SetEnabled(ins, false), exit, PACKAGE_TAG, "Failed to set ifconfig down");
        ERROR_EXIT(otDatasetCreateNewNetwork(ins, &dataset), exit, PACKAGE_TAG, "Failed to create new network");

        dataset.mChannel = list->network->channel;
        dataset.mPanId = list->network->panid;
        dataset.mNetworkKey = param->networkKey;

        ERROR_EXIT(otDatasetSetActive(ins, &dataset), exit, PACKAGE_TAG, "Failed to active dataset");
        ERROR_EXIT(otIp6SetEnabled(ins, true), exit, PACKAGE_TAG, "Failed to set ifconfig up");
    } else if ((!memcmp(param->credentialType, ESP_CREDENTIAL_TYPE_PSKD, sizeof(ESP_CREDENTIAL_TYPE_PSKD)))) {
        ERROR_EXIT(otIp6SetEnabled(ins, false), exit, PACKAGE_TAG, "Failed to set ifconfig down");
        ERROR_EXIT(otIp6SetEnabled(ins, true), exit, PACKAGE_TAG, "Failed to set ifconfig up");

        s_join_state = OT_ERROR_GENERIC;
        ERROR_EXIT(otJoinerStart(ins, param->pskd, NULL, "openthread-esp32", CONFIG_IDF_TARGET, "a17d2505a0-091f68ed7",
                                 NULL, &handle_join_network, NULL),
                   exit, PACKAGE_TAG, "Failed to start joiner");

        vTaskDelay(pdMS_TO_TICKS(2000));
        ERROR_EXIT(s_join_state, exit, PACKAGE_TAG, "Failed to join network");
    } else {
        return NULL;
    }
    ERROR_EXIT(otThreadSetEnabled(ins, true), exit, PACKAGE_TAG, "Failed to thread start");

    memset(&config, 0x00, sizeof(otBorderRouterConfig));
    config.mPreferred = true;
    config.mSlaac = true;
    config.mStable = true;
    config.mOnMesh = true;
    config.mDefaultRoute = (bool)param->defaultRoute;
    ERROR_EXIT(parse_ipv6_prefix_from_string(param->prefix, &config.mPrefix), exit, PACKAGE_TAG,
               "Failed to parse prefix");
    ERROR_EXIT(network_prefix_add(&config), exit, PACKAGE_TAG, "add to set thread prefix");

    ESP_LOGI(PACKAGE_TAG, "<================== Join Thread Network====================>");
    ESP_LOGI(PACKAGE_TAG, "Join network successful"); /* successfully */
    ESP_LOGI(PACKAGE_TAG, "<==========================================================>");

exit:
    esp_openthread_lock_release();
    cJSON *error = cJSON_CreateNumber((uint32_t)ret);
    cJSON *result = ret ? cJSON_CreateString("failed") : cJSON_CreateString("successful");
    cJSON *message = ret ? cJSON_CreateString(" Join Network: Failure") : cJSON_CreateString("Join Network: Success");
    return respond_package(error, result, message);
}

cJSON *add_openthread_network_prefix(cJSON *root)
{
    otError ret = OT_ERROR_NONE;
    char *prefix = NULL;
    bool default_route = false;
    otBorderRouterConfig config;

    FALSE_RETURN(root, OT_ERROR_INVALID_ARGS, PACKAGE_TAG, "Failed to parse the json type of prefix");
    prefix = cJSON_GetStringValue(cJSON_GetObjectItem(root, "prefix"));
    default_route = (bool)cJSON_GetNumberValue(cJSON_GetObjectItem(root, "defaultRoute"));
    FALSE_RETURN(prefix && default_route, OT_ERROR_INVALID_ARGS, PACKAGE_TAG,
                 "Failed to get prefix or parameter from root");

    memset(&config, 0x00, sizeof(otBorderRouterConfig));
    config.mPreferred = true;
    config.mSlaac = true;
    config.mStable = true;
    config.mOnMesh = true;
    config.mDefaultRoute = default_route;
    FALSE_RETURN(!parse_ipv6_prefix_from_string(prefix, &config.mPrefix), OT_ERROR_FAILED, PACKAGE_TAG,
                 "Failed to parse prefix");
    esp_openthread_lock_acquire(portMAX_DELAY);
    ERROR_EXIT(network_prefix_add(&config), exit, PACKAGE_TAG, "Failed to set set thread prefix");
#if OPENTHREAD_CONFIG_BORDER_ROUTER_ENABLE
    ERROR_EXIT(otBorderRouterRegister(ins), exit, PACKAGE_TAG, "Failed to register in data net");
#else
    ERROR_EXIT(otServerRegister(esp_openthread_get_instance()), exit, PACKAGE_TAG, "Failed to register in data net");
#endif
    ESP_LOGI(PACKAGE_TAG, "<================== Add Network Prefix ====================>");
    ESP_LOGI(PACKAGE_TAG, "On mesh prefix: %s", cJSON_GetStringValue(cJSON_GetObjectItem(root, "prefix")));
    ESP_LOGI(PACKAGE_TAG, "Add mesh prefix successful"); /* successfully */
    ESP_LOGI(PACKAGE_TAG, "<==========================================================>");
exit:
    esp_openthread_lock_release();
    cJSON *error = cJSON_CreateNumber((uint32_t)ret);
    cJSON *result = ret ? cJSON_CreateString("failed") : cJSON_CreateString("successful");
    cJSON *message = ret ? cJSON_CreateString("Add Prefix: Failure") : cJSON_CreateString("Add Prefix: Success");
    return respond_package(error, result, message);
}

cJSON *delete_openthread_network_prefix(cJSON *root)
{
    otError ret = OT_ERROR_NONE;
    char *str_prefix = NULL;
    otIp6Prefix ip6_prefix;
    FALSE_RETURN(root, OT_ERROR_INVALID_ARGS, PACKAGE_TAG, "Failed to parse the json type of prefix");
    str_prefix = cJSON_GetStringValue(cJSON_GetObjectItem(root, "prefix"));
    FALSE_RETURN(str_prefix, OT_ERROR_INVALID_ARGS, PACKAGE_TAG, "Failed to get prefix");
    FALSE_RETURN(!parse_ipv6_prefix_from_string(str_prefix, &ip6_prefix), OT_ERROR_FAILED, PACKAGE_TAG,
                 "Failed to parse prefix");

    esp_openthread_lock_acquire(portMAX_DELAY);
    ERROR_EXIT(otBorderRouterRemoveOnMeshPrefix(esp_openthread_get_instance(), &ip6_prefix), exit, PACKAGE_TAG,
               "Failed to set set thread prefix");
#if OPENTHREAD_CONFIG_BORDER_ROUTER_ENABLE
    ERROR_EXIT(otBorderRouterRegister(ins), ESP_FAIL, exit, PACKAGE_TAG, "Failed to register in data net");
#else
    ERROR_EXIT(otServerRegister(esp_openthread_get_instance()), exit, PACKAGE_TAG, "Failed to register in data net");
#endif
    ESP_LOGI(PACKAGE_TAG, "<================= Delete Network Prefix ===================>");
    ESP_LOGI(PACKAGE_TAG, "On mesh prefix: %s", cJSON_GetStringValue(cJSON_GetObjectItem(root, "prefix")));
    ESP_LOGI(PACKAGE_TAG, "Delete mesh prefix successful"); /* successfully */
    ESP_LOGI(PACKAGE_TAG, "<==========================================================>");
exit:
    esp_openthread_lock_release();
    cJSON *error = cJSON_CreateNumber((uint32_t)ret);
    cJSON *result = ret ? cJSON_CreateString("failed") : cJSON_CreateString("successful");
    cJSON *message = ret ? cJSON_CreateString("Delete Prefix: Failure") : cJSON_CreateString("Delete Prefix: Success");
    return respond_package(error, result, message);
}

/*----------------------------------------------------------------------
                       join thread network
----------------------------------------------------------------------*/
static void handle_commissioner_state_changed(otCommissionerState state, void *ctx)
{
    ESP_LOGW(PACKAGE_TAG, "Commissioner State: %d", state);
}
static void handle_commissioner_join_event(otCommissionerJoinerEvent event, const otJoinerInfo *info,
                                           const otExtAddress *address, void *aContext)
{
    static const char *const kEventStrings[] = {
        "start",    // (0) OT_COMMISSIONER_JOINER_START
        "connect",  // (1) OT_COMMISSIONER_JOINER_CONNECTED
        "finalize", // (2) OT_COMMISSIONER_JOINER_FINALIZE
        "end",      // (3) OT_COMMISSIONER_JOINER_END
        "remove",   // (4) OT_COMMISSIONER_JOINER_REMOVED
    };

    ESP_LOGI(PACKAGE_TAG, "Commissioner: Joiner %s", kEventStrings[(uint8_t)event]);
    if (address) {
        ESP_LOGI(PACKAGE_TAG, "Commissioner: Joiner address %x:%x:%x:%x:%x:%x:%x:%x", address->m8[7], address->m8[6],
                 address->m8[5], address->m8[4], address->m8[3], address->m8[2], address->m8[1], address->m8[0]);
    }
}

cJSON *openthread_network_commissioner(cJSON *root)
{
    char *pskd = NULL;
    otInstance *ins = esp_openthread_get_instance();
    otError ret = OT_ERROR_NONE;

    FALSE_RETURN(root, OT_ERROR_INVALID_ARGS, PACKAGE_TAG, "Failed to parse pskd");
    pskd = cJSON_GetStringValue(cJSON_GetObjectItem(root, "pskd"));
    FALSE_RETURN(pskd, OT_ERROR_INVALID_ARGS, PACKAGE_TAG, "Failed to get pskd value");

    esp_openthread_lock_acquire(portMAX_DELAY);
    for (int i = 0; i < 5; i++) {
        switch (otCommissionerGetState(ins)) {
        case OT_COMMISSIONER_STATE_DISABLED:
            ESP_LOGI(PACKAGE_TAG, "commissioner[disable]");
            ERROR_EXIT(
                otCommissionerStart(ins, &handle_commissioner_state_changed, &handle_commissioner_join_event, NULL),
                exit, PACKAGE_TAG, "Failed to start commission");
            break;
        case OT_COMMISSIONER_STATE_PETITION:
            ESP_LOGI(PACKAGE_TAG, "commissioner[petition]");
            break;
        case OT_COMMISSIONER_STATE_ACTIVE: {
            otJoinerDiscerner discerner;
            uint32_t timeout = 120; // s
            memset(&discerner, 0, sizeof(discerner));
            ESP_LOGI(PACKAGE_TAG, "commissioner[active]");

            if (discerner.mLength) {
                ERROR_EXIT(otCommissionerAddJoinerWithDiscerner(ins, &discerner, pskd, timeout), exit, PACKAGE_TAG,
                           "Failed to add joiner with discerner");
            } else {
                ERROR_EXIT(otCommissionerAddJoiner(ins, NULL, pskd, timeout), exit, PACKAGE_TAG,
                           "Failed to add joiner");
            }
        } break;
        default:
            ESP_LOGE(PACKAGE_TAG, "Invaild commissioner state");
            break;
        }
    }
exit:
    esp_openthread_lock_release();
    cJSON *error = cJSON_CreateNumber((uint32_t)ret);
    cJSON *result = ret ? cJSON_CreateString("failed") : cJSON_CreateString("successful");
    cJSON *message = ret ? cJSON_CreateString("Commissioner: Failure") : cJSON_CreateString("Commissioner: Process");
    return respond_package(error, result, message);
}

/*----------------------------------------------------------------------
                       thread network Topology
----------------------------------------------------------------------*/
/*create a task handle for topology, in order to ctrl daignosticTlv state "Running" or "Suspend" */
TaskHandle_t g_topology_task_handle = NULL;
/* a global variable to record the diagnostic Tlv set, which will change
as the change of thread network topology. */
thread_diagnosticTlv_set_t *g_diagnosticTlv_set = NULL;
/* the time for updating the thread networks topology. */
#define TOPOLOGY_UPDATE_TIMEINTERVAL 1000 /* ms */

/**
 * @brief The function to update the diagnostic Tlv set with @param key and @param diag_list
 *
 * @param[in] key      :Thread's rloc16
 * @param[in] diag_list:the list which record the diagnostic tlv information
 */
static void update_diagnosticTlv(char *key, thread_diagnosticTlv_list_t *diag_list)
{
    thread_diagnosticTlv_list_t *head = diag_list->next; /* skip the first invaild node. */
    free(diag_list->diagTlv);                            /* aviod to lack memory, free the first invaild node. */
    free(diag_list);
    update_thread_diagnosticTlv_set(g_diagnosticTlv_set, key, head);
    printf("%s\n", __func__);
}

/**
 * @brief The funtion to get some diagnostic information about Thread's topology and update the diagnostic set.
 *
 * @param[in]  aError        The error when failed to get the response.
 * @param[in]  aMessage      A pointer to the message buffer containing the received Network Diagnostic
 *                           Get response payload. Available only when @param aError is `OT_ERROR_NONE`.
 * @param[in]  aMessageInfo  A pointer to the message info for @param aMessage. Available only when
 *                           @param aError is `OT_ERROR_NONE`.
 */
static void get_diagnosticTlv_information(otError aError, const otMessage *aMessage, const otMessageInfo *aMessageInfo)
{
    thread_diagnosticTlv_list_t *diag_list = (thread_diagnosticTlv_list_t *)malloc(sizeof(thread_diagnosticTlv_list_t));
    init_thread_diagnosticTlv_list(diag_list);
    otNetworkDiagTlv diagTlv;
    otNetworkDiagIterator iterator = OT_NETWORK_DIAGNOSTIC_ITERATOR_INIT;
    otError error;
    char rloc[7];
    char keyRloc[7] = "0xffee";
    while ((error = otThreadGetNextDiagnosticTlv(aMessage, &iterator, &diagTlv)) == OT_ERROR_NONE) {
        if (diagTlv.mType == OT_NETWORK_DIAGNOSTIC_TLV_SHORT_ADDRESS) {
            sprintf(rloc, "0x%04x", diagTlv.mData.mAddr16);
            strcpy(keyRloc, rloc);
        }
        append_thread_diagnosticTlv_list(diag_list, diagTlv);
    }
    update_diagnosticTlv(keyRloc, diag_list);
    printf("%s\n", __func__);
}

/**
 * @brief This function pointer is called when Network Diagnostic Get response is received.
 *
 * @param[in]  aError        The error when failed to get the response.
 * @param[in]  aMessage      A pointer to the message buffer containing the received Network Diagnostic
 *                           Get response payload. Available only when @p aError is `OT_ERROR_NONE`.
 * @param[in]  aMessageInfo  A pointer to the message info for @p aMessage. Available only when
 *                           @p aError is `OT_ERROR_NONE`.
 * @param[in]  aContext      A pointer to application-specific context.
 *
 */
void diagnosticTlv_callback_handler(otError aError, otMessage *aMessage, const otMessageInfo *aMessageInfo,
                                    void *aContext)
{
    if (aError == OT_ERROR_NONE) /* get function will be executed only aError is OT_ERROR_NONE */
    {
        get_diagnosticTlv_information(aError, aMessage, aMessageInfo);
        printf("%s\n", __func__);
    }
}

/* Default TlvTypes for Diagnostic infromation */
static const uint8_t kAllTlvTypes[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 14, 15, 16, 17, 19};
/* MulticastAddr */
static const char *kMulticastAddrAllRouters = "ff02::1";

/**
 * @brief the function will collect network's topology changes and update the set of diagnostic.
 *
 * @return ESP_OK: succeed in get a Network Diagnostic request. ottherwise, fail to do it.
 */
static esp_err_t build_thread_network_topology()
{
    otError error = OT_ERROR_NONE;
    otInstance *ins = esp_openthread_get_instance();
    otIp6Address rloc16address = *otThreadGetRloc(ins);
    otIp6Address multicastAddress;

    esp_openthread_lock_acquire(portMAX_DELAY);
    ESP_RETURN_ON_ERROR(error = otThreadSendDiagnosticGet(ins, &rloc16address, kAllTlvTypes, sizeof(kAllTlvTypes),
                                                          &diagnosticTlv_callback_handler, NULL),
                        PACKAGE_TAG, "Fail to send diagnostic rloc16address.");
    ESP_RETURN_ON_ERROR(error = otIp6AddressFromString(kMulticastAddrAllRouters, &multicastAddress), PACKAGE_TAG,
                        "Fail to convert ipv6 to string.");

    ESP_RETURN_ON_ERROR(error = otThreadSendDiagnosticGet(ins, &multicastAddress, kAllTlvTypes, sizeof(kAllTlvTypes),
                                                          &diagnosticTlv_callback_handler, NULL),
                        PACKAGE_TAG, "Fail to send diagnostic multicastAddress.");
    esp_openthread_lock_release();
    printf("%s\n", __func__);
    return ESP_OK;
}

/**
 * @brief This function to get current thread node's basic information,inlcude
 * Network Name. extended_panid,extended_address,rloc and router number.
 *
 * @param[in] ins A instance of openthread objdect.
 * @return A struct of thread's node information.
 */
thread_node_informaiton_t get_openthread_node_information(otInstance *ins)
{
    thread_node_informaiton_t node;
    if (otThreadGetLeaderData(ins, &node.leader_data))
        ESP_LOGW(PACKAGE_TAG, "Fail to get node's leader data.");

    node.role = otThreadGetDeviceRole(ins);
    node.rloc16 = otThreadGetRloc16(ins);
    memcpy(&node.extended_address, otLinkGetExtendedAddress(ins), OT_EXT_ADDRESS_SIZE);
    memcpy(&node.network_name, otThreadGetNetworkName(ins), OT_NETWORK_NAME_MAX_SIZE);
    memcpy(&node.extended_panid, otThreadGetExtendedPanId(ins), OT_EXT_PAN_ID_SIZE);
    memcpy(node.rloc_address.mFields.m8, otThreadGetRloc(ins), OT_IP6_ADDRESS_SIZE);

    uint8_t maxRouterId = otThreadGetMaxRouterId(ins);
    otRouterInfo router_info;
    node.router_number = 0;
    for (uint8_t i = 0; i <= maxRouterId; ++i) {
        if (otThreadGetRouterInfo(ins, i, &router_info) != OT_ERROR_NONE)
            continue;
        ++node.router_number;
    }
    return node;
}

/**
 * @brief This function create freeRTOS task for miantaining the diagnostic Tlv set in fixed time.
 */
static void ot_task_thread_network_topology(void *arg)
{
    while (true) {
        if (build_thread_network_topology()) {
            ESP_LOGW(PACKAGE_TAG, "Failed to build thread_network topology.");
        } else
            ESP_LOGI(PACKAGE_TAG, "Update thread networks topology set...");
        printf("%s\n", __func__);
        vTaskDelay(TOPOLOGY_UPDATE_TIMEINTERVAL / portTICK_PERIOD_MS);
    }
    destroy_thread_diagnosticTlv_set(g_diagnosticTlv_set);
    vTaskDelete(NULL);
}

/**
 * @brief The function to encode Thread's topology information to a agreement package.
 */
cJSON *get_current_thread_node_information()
{
    thread_node_informaiton_t node = get_openthread_node_information(esp_openthread_get_instance());
    return thread_node_struct_convert2_json(&node);
}

static cJSON *encode_thread_network_topology_package()
{
    cJSON *root = NULL;
    if (g_diagnosticTlv_set == NULL) {
        g_diagnosticTlv_set = (thread_diagnosticTlv_set_t *)malloc(sizeof(thread_diagnosticTlv_set_t));
        init_thread_diagnosticTlv_set(g_diagnosticTlv_set, ESP_OPENTHREAD_INVALID_RLOC16);
    }
    root = dailnosticTlv_set_convert2_json(g_diagnosticTlv_set);
    printf("%s\n", __func__);
    return root;
}

/**
 * @brief The function is to response Thread topology request,if it will create the Diagnostic task which is NULL.
 *      the command given by client would ctrl the Diagnostic task's state "Running" or "Suspend".
 *
 * @param content A pointer points the command package given by client.
 * @return the cJSON type of topology data package.
 */
cJSON *get_thread_network_tolplogy()
{
    // if (g_topology_task_handle == NULL)
    {
        if (g_diagnosticTlv_set == NULL) {
            g_diagnosticTlv_set = (thread_diagnosticTlv_set_t *)malloc(sizeof(thread_diagnosticTlv_set_t));
            init_thread_diagnosticTlv_set(g_diagnosticTlv_set, ESP_OPENTHREAD_INVALID_RLOC16);
        }
        build_thread_network_topology();
        // xTaskCreate(ot_task_thread_network_topology, "ot_br_server_topology", 4096, NULL, 4,
        // &g_topology_task_handle);
        /*for waiting diagnosticTlv to buid Thread's topology. in first time.*/
        vTaskDelay(pdMS_TO_TICKS(500));
    }

    /* stop thread diagnosticTlv task */
    // eTaskState task_state = eTaskGetState(g_topology_task_handle);
    // if (task_state != eDeleted && task_state != eSuspended)
    //     vTaskSuspend(g_topology_task_handle);
    cJSON *root = encode_thread_network_topology_package();
    printf("%s\n", __func__);
    return root;
}
