#include "ot_server_factory.h"

#include "stdio.h"
#include "stdlib.h"
#include "malloc.h"
#include "string.h"

#include "freertos/portmacro.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

#include "cJSON.h"
#include "esp_err.h"
#include "esp_log.h"
#include "esp_check.h"
#include "esp_netif.h"
#include "esp_netif_ip_addr.h"
#include "esp_netif_net_stack.h"
#include "esp_openthread.h"
#include "esp_openthread_lock.h"
#include "openthread/ip6.h"
#include "openthread/dataset.h"
#include "openthread/thread_ftd.h"
#include "openthread/netdata.h"


#define PRINT_LOG 1

const char *PACKAGE_TAG = "ot_server_package";

/*---------------------------------------------
                ot_server_package
-----------------------------------------------*/
/**
 * @brief initialize the instance of tw agreement
 * @param status the ptr of ot_status_t
 * @param list the ptr of network_list_t
 * @return ESP_OK: initialize is ok
 * @return ESP_FAIL: initialize is error
 */
esp_err_t init_ot_server_package(openthread_status_t *status,thread_network_list_t* list)
{
    if(init_default_ot_status(status) == ESP_FAIL)
        return ESP_FAIL;
    if(init_available_thread_networks_list(list) == ESP_FAIL)
        return ESP_FAIL;
    return ESP_OK;
}
/**
 * @brief free the instance of tw agreement
 * @param status the ptr of ot_status_t
 * @param list the ptr of network_list_t
 */
void free_ot_server_package(openthread_status_t* thread_status,thread_network_list_t* list)
{
    free_ot_status(thread_status);
    destroy_available_thread_networks_list(list);
}

/*---------------------------------------------
               thread status
-----------------------------------------------*/
/**
 * @brief get openthread border router status
 * @param thread_status is a ptr of ot_status_t,which will be send to client 
 * @return ESP_OK:
 * @return ESP_FAIL: 
 * @note @param thread_status need to free
 */
esp_err_t get_openthread_ipv6(otInstance *ins, thread_ipv6_status_t *ipv6)
{
     /* 1. linkLocalAddress */ 
    memcpy(&ipv6->link_local_address, otThreadGetLinkLocalIp6Address(ins),sizeof(otIp6Address));
    /* 2. LocalAddress */   
    const otNetifAddress *unicastAddrs = otIp6GetUnicastAddresses(ins);
    for (const otNetifAddress *addr = unicastAddrs; addr; addr = addr->mNext)
    {
        ipv6->local_address  = addr->mAddress;
        if(addr->mAddressOrigin == 1)  //slaac type
            break;
    }
    /* 3. meshLocalAddress */
    memcpy(&ipv6->mesh_local_address, otThreadGetMeshLocalEid(ins),sizeof(otIp6Address));   
    /* 4. meshLocalPrefix */
    memcpy(&ipv6->mesh_local_prefix, otThreadGetMeshLocalPrefix(ins),sizeof(otIp6Prefix));

    return ESP_OK;
}
esp_err_t get_openthread_network(otInstance *ins,thread_network_status_t *network)
{
    char output[64] = "";
    /* 1. name */
    sprintf(output,"%s",otThreadGetNetworkName(ins));
    network->name = (char *)malloc(sizeof(output));
    if(network->name != NULL)
        memcpy(network->name,output,sizeof(output));
    else 
        return ESP_FAIL;
    /* 2. PANID */
    network->panid = otLinkGetPanId(ins);
    /*3. paritionID */
    network->partition_id = otThreadGetPartitionId(ins);
    /*4. XPANID */
    memcpy(&network->xpanid,otThreadGetExtendedPanId(ins),sizeof(otExtendedPanId));
    return ESP_OK;
}

esp_err_t get_openthread_information(otInstance *ins,thread_information_status_t *ot_info)
{
    /* 1.version */
    ot_info->version = otThreadGetVersion();
    /* 2. version_api */
    ot_info->version_api = otNetDataGetVersion(ins);
    /* 3. PSKc */
    otThreadGetPskc(ins,&ot_info->PSKc);
    return ESP_OK;
}

esp_err_t get_openthread_rcp(otInstance *ins,thread_rcp_status_t *rcp)
{
    char output[64] = "";
    /* 1. channel */
    rcp->channel = otLinkGetChannel(ins);
    /* 2. state */
    rcp->state = otThreadGetDeviceRole(ins);
    /* 3. txPower */
    otThreadGetParentAverageRssi(ins,&rcp->txPower);
    /* 4. eui */
    otLinkGetFactoryAssignedIeeeEui64(ins,&rcp->EUI64);
    /* 5. rcp Version */
    sprintf(output,"%s",otPlatRadioGetVersionString(ins));
    rcp->version = (char *)malloc(sizeof(output));
    if(rcp->version != NULL)
        memcpy(rcp->version,output,sizeof(output));
    else 
        return ESP_FAIL;
    return ESP_OK;
}

esp_err_t get_openthread_wpan(otInstance *ins,thread_wpan_status_t *wpan)
{

    if(strcmp(otThreadDeviceRoleToString(otThreadGetDeviceRole(ins)),"detached"))
    {
        wpan->service = (char *)malloc(sizeof("associated"));
        if(wpan->service != NULL)
            memcpy(wpan->service,"associated",sizeof("associated"));
        else 
        return ESP_FAIL;
    }
    else
    {
        wpan->service = (char *)malloc(sizeof("associating"));
        if(wpan->service != NULL)
            memcpy(wpan->service,"associating",sizeof("associating"));
        else 
        return ESP_FAIL;
    }
    return ESP_OK;
}

esp_err_t get_openthread_others(otInstance *ins)
{
    char extaddr[OT_IP6_PREFIX_STRING_SIZE];
    otIp6PrefixToString((const otIp6Prefix *)otLinkGetExtendedAddress(ins),extaddr,OT_IP6_PREFIX_STRING_SIZE);

    char rloc[OT_IP6_ADDRESS_STRING_SIZE];
    otIp6AddressToString((const otIp6Address *)otThreadGetRloc(ins),rloc,OT_IP6_ADDRESS_STRING_SIZE);

    ESP_LOGI(PACKAGE_TAG,"extended address:%s",extaddr);
    ESP_LOGI(PACKAGE_TAG,"RLOC:%s",rloc);
    return ESP_OK;
}

esp_err_t get_openthread_status(openthread_status_t* thread_status)
{
    /* get the api of openthread */
    otInstance *ins = esp_openthread_get_instance();  
    if(ins == NULL) {
        ESP_LOGI(PACKAGE_TAG,"fail to get instance!");
        return ESP_FAIL;
    }
    /* get openthread border router information */
    /* ipv6 */
    ESP_RETURN_ON_ERROR(get_openthread_ipv6(ins, &thread_status->ipv6),PACKAGE_TAG, "Failed to get status of ipv6");
    /* network */
    ESP_RETURN_ON_ERROR(get_openthread_network(ins,&thread_status->network),PACKAGE_TAG, "Failed to get status of network");
    /* ot information */
    ESP_RETURN_ON_ERROR(get_openthread_information(ins,&thread_status->information),PACKAGE_TAG, "Failed to get status of information");
    /* rcp */
    ESP_RETURN_ON_ERROR(get_openthread_rcp(ins,&thread_status->rcp),PACKAGE_TAG, "Failed to get status of rcp");
    /* wpan */
    ESP_RETURN_ON_ERROR(get_openthread_wpan(ins,&thread_status->wpan),PACKAGE_TAG, "Failed to get status of wpan");
    /* other */
    ESP_RETURN_ON_ERROR(get_openthread_others(ins),PACKAGE_TAG, "Failed to get status of others");

#if PRINT_LOG == 1
    ESP_LOGI(PACKAGE_TAG,"<==================== Thread Status =======================>");
    ESP_LOGI(PACKAGE_TAG,"openthread status is collected complete.");
    ESP_LOGI(PACKAGE_TAG,"<==========================================================>");
#endif

    return ESP_OK;
}

/**
 * @brief pack the thread status to the json style 
 * @param msg the ptr of thread_status's intance
 * @return the cjson about thread_status
 */
cJSON * encode_thread_status_package()
{
    data_package_t tw = 
    {
        .version =  TW_AGREEMENT_VERSION,
        .content =  NULL
    };

    cJSON* root = cJSON_CreateObject();
    cJSON_AddItemToObject(root, "version", cJSON_CreateString(tw.version));
    
    openthread_status_t status; 
    if(get_openthread_status(&status) == ESP_FAIL)                    /* update the thread status struct */  
        return root;

    cJSON * content = NULL;
    content = ot_status_struct_convert2_json(&status);   //require to objdect address
    cJSON_AddItemToObject(root, "content", content);

    free_ot_status(&status);
    return root;
}
/**
 * @brief decode the thread status to the json style 
 * @param agr the ptr of ot_server_package intance
 * @return ESP_OK
 */
esp_err_t decode_thread_status_package(data_package_t *agr)
{
    return ESP_OK;
}

/*---------------------------------------------
        scan thread available networks
-----------------------------------------------*/
/**
 * @brief handle active scan result event
 */
thread_network_list_t *g_networkList = NULL;
uint8_t g_avainetwork_id = 0;

/* a semaphore for presenting the scanning action is completed. */
SemaphoreHandle_t xSemaphore_scanAction;    

void build_availableNetworks_list(otActiveScanResult *aResult)
{
    g_avainetwork_id++;
    thread_network_information_t network;

    network.id = g_avainetwork_id;
    memcpy(&network.NetworkName,&aResult->mNetworkName,sizeof(otNetworkName));
    memcpy(&network.ExtendedPanId.m8,&aResult->mExtendedPanId.m8,sizeof(otExtendedPanId));
    network.PanId = aResult->mPanId;
    memcpy(&network.ExtAddress.m8,&aResult->mExtAddress.m8,sizeof(otExtAddress));
    network.Channel = aResult->mChannel;
    network.Rssi = aResult->mRssi;
    network.LQI = aResult->mLqi;

    append_available_thread_networks_list(g_networkList,network);
    
#if PRINT_LOG == 1
    ESP_LOGI(PACKAGE_TAG,"<==================== Thread Discover ======================>");
    ESP_LOGI(PACKAGE_TAG,"id:%d",network.id);
    ESP_LOGI(PACKAGE_TAG,"network:%s",network.NetworkName);
    ESP_LOGI(PACKAGE_TAG,"<==========================================================>");
#endif
    return;
}
void HandleActiveScanEvent(otActiveScanResult *aResult,void *aContext)
{
    if((aResult) == NULL) {
        xSemaphoreGive(xSemaphore_scanAction);
    }
    else {
        build_availableNetworks_list(aResult);
    }
        
}

#define SCAN_RESULT(aStatus)   \
    do                         \
    {                          \
        if ((aStatus) != 0)    \
        {                      \
            goto exit;         \
        }                      \
    } while (false)

otError get_openthread_available_networks()
{ 
    otError error = OT_ERROR_NONE;
    uint32_t scanChannels = 0; 
    esp_openthread_lock_acquire(portMAX_DELAY);
    for(int i=0; i<10000;i++);   //sample delay for sync
    SCAN_RESULT(
        error = otThreadDiscover(   
                                esp_openthread_get_instance(), 
                                scanChannels, 
                                OT_PANID_BROADCAST, 
                                false, 
                                false,
                                &HandleActiveScanEvent, 
                                NULL
                            ));
    esp_openthread_lock_release();
    error = OT_ERROR_PENDING;
exit:
    return error;
}
/**
 * @brief pack the thread networks list to the json style 
 * @param nklist the ptr of network_list_t, which record the available thread network
 * @return the cjson about thread networks
 */
cJSON * encode_avai_thread_networks_package()
{
    data_package_t tw = 
    {
        .version =  TW_AGREEMENT_VERSION,
        .content =  NULL,
    };

    cJSON* root = cJSON_CreateObject();
    cJSON_AddItemToObject(root, "version", cJSON_CreateString(tw.version));

    destroy_available_thread_networks_list(g_networkList);

    g_networkList = (thread_network_list_t *)malloc(sizeof(thread_network_list_t));;
    g_avainetwork_id = 0;
    
    init_available_thread_networks_list(g_networkList);

    xSemaphore_scanAction = xSemaphoreCreateBinary();
    get_openthread_available_networks();
    xSemaphoreTake(xSemaphore_scanAction,portMAX_DELAY);

    if(g_networkList == NULL)
        return root;

    g_networkList = g_networkList->next;  //skip head node

    cJSON *networks = cJSON_CreateArray();
    while(g_networkList!=NULL)
    {
        cJSON * node = network_struct_convert2_json(g_networkList->network);
        cJSON_AddItemToArray(networks,node);
        g_networkList=g_networkList->next;
    }
    cJSON *content =  cJSON_CreateObject();
    cJSON_AddItemToObject(content,"threadNetworks",networks);
    cJSON_AddItemToObject(root, "content", content);
    return root;
}

/**
 * @brief decode the thread network to the json style 
 * @param agr the ptr of ot_server_package intance
 * @return ESP_OK
 */
esp_err_t decode_avai_thread_networks_package(data_package_t *agr)
{
    return ESP_OK;
}

