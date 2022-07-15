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

#include "esp_br_web_package.h"

#include "malloc.h"
#include "stdio.h"
#include "stdlib.h"
#include "string.h"

#include "freertos/FreeRTOS.h"
#include "freertos/portmacro.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

#include "cJSON.h"
#include "esp_check.h"
#include "esp_err.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_netif_ip_addr.h"
#include "esp_netif_net_stack.h"
#include "esp_openthread.h"
#include "esp_openthread_lock.h"
#include "openthread/dataset.h"
#include "openthread/dataset_ftd.h"
#include "openthread/ip6.h"
#include "openthread/netdata.h"
#include "openthread/netdiag.h"
#include "openthread/thread_ftd.h"

#include "esp_heap_caps.h"

#define PACKAGE_TAG "web_package"

/*----------------------------------------------------------------------
                       web_package check
----------------------------------------------------------------------*/
/**
 * @brief Function is to check the received package whether is correct or not simply.
 *
 * @param[in] root The json type of received package.
 * @return ESP_OK: The received package is vaild, otherwise is invaild.
 */
esp_err_t verify_web_data_package(cJSON *root)
{
    cJSON *temp = cJSON_GetObjectItem(root, "version");
    if (!(temp)) {
        ESP_LOGW(PACKAGE_TAG, "Fail to parse package.");
        return ESP_FAIL;
    } else {
        if (strcmp(temp->valuestring, WEB_PACKAGE_VERSION_NUMBER)) // mismatch
        {
            ESP_LOGW(PACKAGE_TAG, "version number is mismatch.");
            return ESP_FAIL;
        }
    }
    return ESP_OK;
}
/*----------------------------------------------------------------------
                       server response message
----------------------------------------------------------------------*/
/**
 * @brief enum the case of response to client's request
 */
typedef enum {
    RESPONSE_RESULT_SUCCESS,
    RESPONSE_RESULT_FAIL,
} repsonse_result_t;
/**
 * @brief The functio is to encode @param msg to the json type of package.
 *
 * @param[in] res An enum's instance to mean the package is type.
 * @param[in] msg A string mean the main content of package.
 * @return the cSJON type of the response package.
 */
static cJSON *encode_response_client_package(repsonse_result_t res, char *msg)
{
    web_data_package_t tw = {.version = WEB_PACKAGE_VERSION_NUMBER, .content = NULL};
    cJSON *root = cJSON_CreateObject();
    cJSON_AddItemToObject(root, "version", cJSON_CreateString(tw.version));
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
    memcpy(&ipv6->link_local_address, otThreadGetLinkLocalIp6Address(ins),
           sizeof(otIp6Address));                                       /* 1. linkLocalAddress */
    const otNetifAddress *unicastAddrs = otIp6GetUnicastAddresses(ins); /* 2. LocalAddress */
    for (const otNetifAddress *addr = unicastAddrs; addr; addr = addr->mNext) {
        ipv6->local_address = addr->mAddress;
        if (addr->mAddressOrigin == 1) // slaac type
            break;
    }
    memcpy(&ipv6->mesh_local_address, otThreadGetMeshLocalEid(ins), sizeof(otIp6Address));  /* 3. meshLocalAddress */
    memcpy(&ipv6->mesh_local_prefix, otThreadGetMeshLocalPrefix(ins), sizeof(otIp6Prefix)); /* 4. meshLocalPrefix */

    return ESP_OK;
}

static esp_err_t get_openthread_network(otInstance *ins, thread_network_status_t *network)
{
    char output[64] = "";
    sprintf(output, "%s", otThreadGetNetworkName(ins));
    if (strlen(output) + 1 > sizeof(otNetworkName)) {
        ESP_LOGW(PACKAGE_TAG, "Network name is too long.");
        return ESP_FAIL;
    }
    memcpy(&network->name, output, strlen(output) + 1);                               /* 1. name */
    network->panid = otLinkGetPanId(ins);                                             /* 2. PANID */
    network->partition_id = otThreadGetPartitionId(ins);                              /*3. paritionID */
    memcpy(&network->xpanid, otThreadGetExtendedPanId(ins), sizeof(otExtendedPanId)); /*4. XPANID */
    return ESP_OK;
}

static esp_err_t get_openthread_information(otInstance *ins, thread_information_status_t *ot_info)
{
    ot_info->version = otThreadGetVersion();         /* 1. version */
    ot_info->version_api = otNetDataGetVersion(ins); /* 2. version_api */
    otThreadGetPskc(ins, &ot_info->PSKc);            /* 3. PSKc */
    return ESP_OK;
}

static esp_err_t get_openthread_rcp(otInstance *ins, thread_rcp_status_t *rcp)
{
    char output[64] = "";
    rcp->channel = otLinkGetChannel(ins);                    /* 1. channel */
    rcp->state = otThreadGetDeviceRole(ins);                 /* 2. state */
    otThreadGetParentAverageRssi(ins, &rcp->txpower);        /* 3. txPower */
    otLinkGetFactoryAssignedIeeeEui64(ins, &rcp->EUI64);     /* 4. eui */
    sprintf(output, "%s", otPlatRadioGetVersionString(ins)); /* 5. rcp Version */
    rcp->version = (char *)malloc(sizeof(output));
    if (rcp->version != NULL)
        memcpy(rcp->version, output, sizeof(output));
    else {
        ESP_LOGW(PACKAGE_TAG, "Fail to malloc memory for rcp version.");
        return ESP_FAIL;
    }
    return ESP_OK;
}

static esp_err_t get_openthread_wpan(otInstance *ins, thread_wpan_status_t *wpan)
{
    if (strcmp(otThreadDeviceRoleToString(otThreadGetDeviceRole(ins)), "detached"))
        memcpy(wpan->service, WPAN_STATUS_ASSOCIATED, sizeof(WPAN_STATUS_ASSOCIATED));
    else
        memcpy(wpan->service, WPAN_STATUS_ASSICIATING, sizeof(WPAN_STATUS_ASSICIATING));
    return ESP_OK;
}

/**
 * @brief The funciton is to get openthread border router status.
 * include ipv6, network,node informatin,rcp and wpan.
 *
 * @param[in] thread_status A pointer to save the status of openthread.
 * @return ESP_OK: succeed in get status, otherwise fail it.
 * @note @param thread_status need to free
 */
static esp_err_t get_openthread_status(openthread_status_t *thread_status)
{
    otInstance *ins = esp_openthread_get_instance(); /* get the api of openthread */
    if (ins == NULL) {
        ESP_LOGW(PACKAGE_TAG, "Fail to get instance!");
        return ESP_FAIL;
    }
    /* get openthread border router information */
    ESP_RETURN_ON_ERROR(get_openthread_ipv6(ins, &thread_status->ipv6), PACKAGE_TAG,
                        "Failed to get status of ipv6"); /* ipv6 */
    ESP_RETURN_ON_ERROR(get_openthread_network(ins, &thread_status->network), PACKAGE_TAG,
                        "Failed to get status of network"); /* network */
    ESP_RETURN_ON_ERROR(get_openthread_information(ins, &thread_status->information), PACKAGE_TAG,
                        "Failed to get status of information"); /* ot information */
    ESP_RETURN_ON_ERROR(get_openthread_rcp(ins, &thread_status->rcp), PACKAGE_TAG,
                        "Failed to get status of rcp"); /* rcp */
    ESP_RETURN_ON_ERROR(get_openthread_wpan(ins, &thread_status->wpan), PACKAGE_TAG, "Failed to get status of wpan");
    /* wpan */ /* other */

    ESP_LOGD(PACKAGE_TAG, "<==================== Thread Status =======================>");
    ESP_LOGD(PACKAGE_TAG, "openthread status is collected complete.");
    ESP_LOGD(PACKAGE_TAG, "<==========================================================>");

    return ESP_OK;
}

/**
 * @brief The function is to get openthread status and pack it to the json type.
 *
 * @return the cJSON type of openthread status.
 */
cJSON *response_thread_status_package()
{
    web_data_package_t tw = {.version = WEB_PACKAGE_VERSION_NUMBER, .content = NULL};

    cJSON *root = cJSON_CreateObject();
    cJSON_AddItemToObject(root, "version", cJSON_CreateString(tw.version));

    openthread_status_t status;
    if (get_openthread_status(&status) == ESP_FAIL) /* update the thread status struct */
    {
        ESP_LOGW(PACKAGE_TAG, "Fail to get openthread status!");
        free_ot_status(&status);
        return root;
    }

    cJSON *content = NULL;
    content = ot_status_struct_convert2_json(&status); /* require to objdect address */
    cJSON_AddItemToObject(root, "content", content);

    free_ot_status(&status);
    return root;
}
/**
 * @brief decode the thread status to the json style
 * @param agr the ptr of web_package intance
 * @return ESP_OK
 */
esp_err_t decode_thread_status_package(web_data_package_t *package)
{
    return ESP_OK;
}

/*----------------------------------------------------------------------
               scan thread available networks
----------------------------------------------------------------------*/
/* a list for recording thread available network */
thread_network_list_t *g_networkList = NULL;
/* am unsigned char variable for counting the number of thread available networks */
uint8_t g_avainetwork_id = 0;
/* a semaphore for presenting the scanning action is completed. */
SemaphoreHandle_t semaphore_discover_done = NULL;
/**
 * @brief Thread function is to build an available Thread networks list with @param result.
 *
 * @param[in] result The returning result of function "otThreadDiscover()"
 */
static void build_availableNetworks_list(otActiveScanResult *result)
{
    g_avainetwork_id++;
    thread_network_information_t network;

    network.id = g_avainetwork_id;
    memcpy(&network.network_name, &result->mNetworkName, sizeof(otNetworkName));
    memcpy(&network.extended_panid.m8, &result->mExtendedPanId.m8, sizeof(otExtendedPanId));
    network.panid = result->mPanId;
    memcpy(&network.extended_address.m8, &result->mExtAddress.m8, sizeof(otExtAddress));
    network.channel = result->mChannel;
    network.rssi = result->mRssi;
    network.lqi = result->mLqi;

    append_available_thread_networks_list(g_networkList, network);

    ESP_LOGI(PACKAGE_TAG, "<==================== Thread Discover ======================>");
    ESP_LOGI(PACKAGE_TAG, "id:%d", network.id);
    ESP_LOGI(PACKAGE_TAG, "network:%s", network.network_name);
    ESP_LOGD(PACKAGE_TAG, "Discover available network.");
    ESP_LOGI(PACKAGE_TAG, "<==========================================================>");
    return;
}

/**
 * @brief The function is to handle the returning result of @function of "otThreadDiscover()", exit or registor
 * @param[in] result   The result of discvoering,inlcude some parameter for Thread network.
 * @param[in] context  disbaled.
 */
static void handle_active_scan_event(otActiveScanResult *result, void *context)
{
    if ((result) == NULL) {
        xSemaphoreGive(semaphore_discover_done);
    } else {
        build_availableNetworks_list(result);
    }
}

/**
 * @brief The funciton is to call @function "otThreadDiscover()" to get openthread available networks.

 * @return OT_ERROR_NONE: no error happen in the process of discovering networks, on the contrary in other cases.
 */
static otError get_openthread_available_networks(void)
{
    esp_err_t ret = ESP_OK;
    otError error = OT_ERROR_NONE;
    uint32_t scanChannels = 0;
    if (ret)
        return error;
    esp_openthread_lock_acquire(portMAX_DELAY);
    ESP_GOTO_ON_ERROR(error = otThreadDiscover(esp_openthread_get_instance(), scanChannels, OT_PANID_BROADCAST, false,
                                               false, &handle_active_scan_event, NULL),
                      exit, PACKAGE_TAG, "Fail to discover network.");
    esp_openthread_lock_release();
    error = OT_ERROR_PENDING;
exit:
    return error;
}

/**
 * @brief The function is to pack the thread networks list to the json style,
 *        which callback @function "otThreadDiscover()" to get the result of discovering available networks.
 *        and build a list of available Thread networks.
 *
 * @return the cJSON type of the available thread networks/
 */
cJSON *response_available_thread_networks_package()
{
    web_data_package_t tw = {
        .version = WEB_PACKAGE_VERSION_NUMBER,
        .content = NULL,
    };

    cJSON *root = cJSON_CreateObject();
    cJSON_AddItemToObject(root, "version", cJSON_CreateString(tw.version));

    destroy_available_thread_networks_list(g_networkList);

    g_networkList = (thread_network_list_t *)malloc(sizeof(thread_network_list_t));
    g_avainetwork_id = 0;

    init_available_thread_networks_list(g_networkList);

    if (!semaphore_discover_done)
        semaphore_discover_done = xSemaphoreCreateBinary(); /* create a binary semaphore */
    get_openthread_available_networks();

    xSemaphoreTake(semaphore_discover_done, portMAX_DELAY); /* wait for scan to end. */

    if (g_networkList == NULL) {
        ESP_LOGW(PACKAGE_TAG, "No network can discovered.");
        return root;
    }

    thread_network_list_t *head = g_networkList->next; /* skip head node */

    cJSON *networks = cJSON_CreateArray();
    while (head != NULL) {
        cJSON *node = network_struct_convert2_json(head->network);
        cJSON_AddItemToArray(networks, node);
        head = head->next;
    }

    cJSON *content = cJSON_CreateObject();
    cJSON_AddItemToObject(content, "threadNetworks", networks);
    cJSON_AddItemToObject(root, "content", content);
    return root;
}

/**
 * @brief Thefunction is to decode the thread network to the json style
 *
 * @param package An api of "scan" agreement package
 * @return ESP_OK
 * @note for subsequent functions.
 */
esp_err_t decode_available_thread_networks_package(thread_network_information_t *package)
{
    return ESP_OK;
}

/*----------------------------------------------------------------------
                       form thread network
----------------------------------------------------------------------*/
/**
 * @brief The function to add the prefix's field,if the prefix lacks it
 *
 * @param[in] prefix  A string of the address's prefix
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
 * @param[in] content A cJSON pointer to an api of 'form' agreement package's content/
 * @return The cSJON message about @param content whether is error to client.
 */
cJSON *response_form_openthread_network(cJSON *content)
{
    thread_network_form_param_t param = form_param_json_convert2_struct(content);
    cJSON *ret = NULL;
    if (param.check != FORM_ERROR_NONE) {
        switch (param.check) {
        case FORM_ERROR_TYPE:
            ESP_LOGW(PACKAGE_TAG, "Package type is error.");
            ret = encode_response_client_package(RESPONSE_RESULT_FAIL, "Package type is error.");
            break;
        case FORM_ERROR_NETWORK_NAME:
            ESP_LOGW(PACKAGE_TAG, "Network Name is empty or too long.");
            ret = encode_response_client_package(RESPONSE_RESULT_FAIL, "Network Name is empty or too long.");
            break;
        case FORM_ERROR_NETWORK_CHANNEL:
            ESP_LOGW(PACKAGE_TAG, "Channel ranges 11 to 26.");
            ret = encode_response_client_package(RESPONSE_RESULT_FAIL, "Channel ranges 11 to 26.");
            break;
        case FORM_ERROR_NETWORK_PANID:
            ESP_LOGW(PACKAGE_TAG, "PANID requried \"0x\" prefix.");
            ret = encode_response_client_package(RESPONSE_RESULT_FAIL, "PANID requried \"0x\" prefix.");
            break;
        case FORM_ERROR_NETWORK_EXTPANID:
            ESP_LOGW(PACKAGE_TAG, "Extended PANID required 16 bytes(0-f).");
            ret = encode_response_client_package(RESPONSE_RESULT_FAIL, "Extended PANID required 16 bytes(0-f).");
            break;
        case FORM_ERROR_NETWORK_KEY:
            ESP_LOGW(PACKAGE_TAG, "Network Key required 32 bytes(0-f).");
            ret = encode_response_client_package(RESPONSE_RESULT_FAIL, "Network Key required 32 bytes(0-f).");
            break;
        default:
            ESP_LOGW(PACKAGE_TAG, "None.");
            ret = encode_response_client_package(RESPONSE_RESULT_FAIL, "None.");
            break;
        }
        return ret;
    }

    otInstance *ins = esp_openthread_get_instance();
    add_prefix_field(param.on_mesh_prefix); /*the prefix need to point the length of field*/
    otOperationalDataset dataset = {.mNetworkName = param.network_name,
                                    .mNetworkKey = param.key,
                                    .mChannel = param.channel,
                                    .mExtendedPanId = param.extended_panid,
                                    .mPanId = param.panid};

    if (otDatasetCreateNewNetwork(ins, &dataset)) /* form active dataset */
    {
        ESP_LOGW(PACKAGE_TAG, "Fail to active dataset.");
        ret = encode_response_client_package(RESPONSE_RESULT_FAIL, "Fail to active dataset.");
        return ret;
    }
    if (otIp6SetEnabled(ins, true)) /* ifconfig up */
    {
        ESP_LOGW(PACKAGE_TAG, "Fail to ifconfig up.");
        ret = encode_response_client_package(RESPONSE_RESULT_FAIL, "Fail to ifconfig up.");
        return ret;
    }
    if (otThreadSetEnabled(ins, true)) /* thread start */
    {
        ESP_LOGW(PACKAGE_TAG, "Fail to thread start.");
        ret = encode_response_client_package(RESPONSE_RESULT_FAIL, "Fail to thread start.");
        return ret;
    }

    ESP_LOGD(PACKAGE_TAG, "<==================== Thread Form ======================>");
    ESP_LOGD(PACKAGE_TAG, "name:%s", param.network_name.m8);
    ESP_LOGD(PACKAGE_TAG, "prefix:%s", param.on_mesh_prefix);
    ESP_LOGD(PACKAGE_TAG, "panid:0x%hx", param.panid);
    ESP_LOGD(PACKAGE_TAG, "channel:%d", param.channel);
    ESP_LOGD(PACKAGE_TAG, "default_route:%d", param.default_route);
    ESP_LOGD(PACKAGE_TAG, "<==========================================================>");
    ret = encode_response_client_package(RESPONSE_RESULT_SUCCESS, "Succeed in forming network!");

    free_network_form_param(&param);
    return ret;
}

/*----------------------------------------------------------------------
                       thread network Topology
----------------------------------------------------------------------*/
/* a global variable to record the diagnostic Tlv set, which will change
as the change of thread network topology. */
thread_diagnosticTlv_set_t *g_diagnosticTlv_set = NULL;
/* the time for updating the thread networks topology. */
#define TOPOLOGY_UPDATE_TIMEINTERVAL 2000 /* ms */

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
    if (error != OT_ERROR_NONE)
        return;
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
        get_diagnosticTlv_information(aError, aMessage, aMessageInfo);
}

/* Default TlvTypes for Diagnostic infromation */
static const uint8_t kAllTlvTypes[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 14, 15, 16, 17, 19};
/* MulticastAddr */
static const char *kMulticastAddrAllRouters = "ff03::2";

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
 * @brief The function to encode Thread's current node's information to a agreement package.
 */
cJSON *encode_thread_node_information_package()
{
    web_data_package_t tw = {.version = WEB_PACKAGE_VERSION_NUMBER, .content = NULL};
    cJSON *root = cJSON_CreateObject();
    cJSON_AddItemToObject(root, "version", cJSON_CreateString(tw.version));
    thread_node_informaiton_t node = get_openthread_node_information(esp_openthread_get_instance());
    cJSON *ret = thread_node_struct_convert2_json(&node);
    cJSON *content = cJSON_CreateObject();
    cJSON_AddItemToObject(content, "current_node", ret);
    cJSON_AddItemToObject(root, "content", content);
    return root;
}

/**
 * @brief This function create freeRTOS task for miantaining the diagnostic Tlv set in fixed time.
 */
static void ot_task_thread_network_topology(void *arg)
{
    while (true) {
        if (build_thread_network_topology()) {
            ESP_LOGW(PACKAGE_TAG, "Fail to build thread_network topology.");
        } else
            ESP_LOGI(PACKAGE_TAG, "update thread networks topology set...");

        vTaskDelay(TOPOLOGY_UPDATE_TIMEINTERVAL / portTICK_PERIOD_MS);
    }
    destroy_thread_diagnosticTlv_set(g_diagnosticTlv_set);
    vTaskDelete(NULL);
}

/**
 * @brief The function to encode Thread's topology information to a agreement package.
 */
static cJSON *encode_thread_network_topology_package()
{
    if (g_diagnosticTlv_set == NULL) {
        g_diagnosticTlv_set = (thread_diagnosticTlv_set_t *)malloc(sizeof(thread_diagnosticTlv_set_t));
        init_thread_diagnosticTlv_set(g_diagnosticTlv_set, "0x0000");
    }

    cJSON *content = cJSON_CreateObject();
    cJSON *topology = dailnosticTlv_set_convert2_json(g_diagnosticTlv_set);
    cJSON_AddItemToObject(content, "topology", topology);

    thread_node_informaiton_t ret = get_openthread_node_information(esp_openthread_get_instance());
    cJSON *node = thread_node_struct_convert2_json(&ret);
    cJSON_AddItemToObject(content, "current_node", node);
    return content;
}

/*create a task handle for topology, in order to ctrl daignosticTlv state "Running" or "Suspend" */
TaskHandle_t Topology_Task_Handle = NULL;

/**
 * @brief The function is to response Thread topology request,if it will create the Diagnostic task which is NULL.
 *      the command given by client would ctrl the Diagnostic task's state "Running" or "Suspend".
 *
 * @param content A pointer points the command package given by client.
 * @return the cJSON type of topology data package.
 */
cJSON *response_thread_network_tolplogy(cJSON *content)
{
    if (Topology_Task_Handle == NULL) {
        if (g_diagnosticTlv_set == NULL) {
            g_diagnosticTlv_set = (thread_diagnosticTlv_set_t *)malloc(sizeof(thread_diagnosticTlv_set_t));
            init_thread_diagnosticTlv_set(g_diagnosticTlv_set, "0x0000");
        }
        xTaskCreate(ot_task_thread_network_topology, "ot_br_server_topology", 4096, NULL, 4, &Topology_Task_Handle);
        vTaskDelay(TOPOLOGY_UPDATE_TIMEINTERVAL /
                   portTICK_PERIOD_MS); /*for waiting diagnosticTlv to buid Thread's topology. in first time.*/
        ESP_LOGI(PACKAGE_TAG, "<==================== Thread Topology =======================>");
        ESP_LOGI(PACKAGE_TAG, "thread diagnostic Tlv task start.");
        ESP_LOGI(PACKAGE_TAG, "<============================================================>");
    }

    web_data_package_t tw = {.version = WEB_PACKAGE_VERSION_NUMBER, .content = NULL};
    cJSON *root = cJSON_CreateObject();
    cJSON_AddItemToObject(root, "version", cJSON_CreateString(tw.version));

    cJSON *command = cJSON_GetObjectItem(content, "topology");
    cJSON *result = NULL;

    if (!strcmp(command->valuestring, "Running")) /* command: Running topology.*/
    {
        if (eTaskGetState(Topology_Task_Handle) == eSuspended)
            vTaskResume(Topology_Task_Handle);
        result = encode_thread_network_topology_package();
        cJSON_AddItemToObject(root, "content", result);

    } else if (!strcmp(command->valuestring, "Suspend")) /* command: Suspend topology.*/
    {
        eTaskState task_state = eTaskGetState(Topology_Task_Handle);
        if (task_state != eDeleted && task_state != eSuspended)
            vTaskSuspend(Topology_Task_Handle);
        ESP_LOGI(PACKAGE_TAG, "Suspend Diagnostic task.");
    } else
        ESP_LOGW(PACKAGE_TAG, "Invaild Command.");

    return root;
}
