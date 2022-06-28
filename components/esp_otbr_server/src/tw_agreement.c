#include "tw_agreement.h"

#include "esp_log.h"
#include "esp_netif.h"
#include "esp_netif_ip_addr.h"
#include "esp_netif_net_stack.h"
#include "esp_openthread.h"
#include "esp_openthread_lock.h"
#include "openthread/ip6.h"
#include "openthread/dataset.h"
#include "openthread/thread_ftd.h"
#include "openthread/netdata.h"
#include "freertos/portmacro.h"

#define PRINT_LOG 1

const char *AGREEMENT_TAG="tw_agreement";

/*---------------------------------------------
                tw_agreement
-----------------------------------------------*/
/**
 * @brief initialize the instance of tw agreement
 * @param status the ptr of ot_status_t
 * @param list the ptr of network_list_t
 * @return ESP_OK: initialize is ok
 * @return ESP_FAIL: initialize is error
 */
esp_err_t init_tw_agreement(ot_status_t *status,network_list_t* list)
{
    if(init_default_ot_status(status) == ESP_FAIL)
        return ESP_FAIL;
    if(init_avai_thread_networks_list(list) == ESP_FAIL)
        return ESP_FAIL;
    return ESP_OK;
}
/**
 * @brief free the instance of tw agreement
 * @param status the ptr of ot_status_t
 * @param list the ptr of network_list_t
 */
void free_tw_agreement(ot_status_t* thread_status,network_list_t* list)
{
    free_ot_status(thread_status);
    destroy_avai_thread_networks_list(list);
}

/*---------------------------------------------
                usual method
-----------------------------------------------*/
void m8type_to_string(uint8_t m8[],char str[])
{
    for(int i=0,j=0;i<16;i+=2,j++)
    {
        str[i] = (m8[j]&(0xf0)) >> 4;
        if(str[i] <= 9 )
            str[i] = str[i] + '0';
        else
            str[i] = str[i] -10 + 'a';

        str[i+1] = (m8[j]&(0x0f));
        if(str[i+1] <= 9 )
            str[i+1] = str[i+1] + '0';
        else
            str[i+1] = str[i+1] -10 + 'a';
    }
    str[16]='\0';
}
void m16type_to_ipv6(uint8_t m16[],char str[])
{
    for(int i=0,j=0;i<32;i+=2,j++)
    {
        str[i] = (m16[j]&(0xf0)) >> 4;
        if(str[i] <= 9 )
            str[i] = str[i] + '0';
        else
            str[i] = str[i] -10 + 'a';

        str[i+1] = (m16[j]&(0x0f));
        if(str[i+1] <= 9 )
            str[i+1] = str[i+1] + '0';
        else
            str[i+1] = str[i+1] -10 + 'a';
    }
    str[16]='\0';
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

esp_err_t get_openthread_ipv6(otInstance *ins, sta_ipv6_t *ipv6)
{
      
    char address[OT_IP6_ADDRESS_STRING_SIZE];
    char prefix[OT_IP6_PREFIX_STRING_SIZE];
    /* 1. linkLocalAddress */ 
    otIp6AddressToString((const otIp6Address *)otThreadGetLinkLocalIp6Address(ins),address,OT_IP6_ADDRESS_STRING_SIZE);
    ipv6->linkLocalAddress = (char *)malloc(sizeof(address));
    if(ipv6->linkLocalAddress != NULL)
        memcpy(ipv6->linkLocalAddress,address,sizeof(address));
    else 
        return ESP_FAIL;

    /* 2. LocalAddress */    
    const otNetifAddress *unicastAddrs = otIp6GetUnicastAddresses(ins);
    for (const otNetifAddress *addr = unicastAddrs; addr; addr = addr->mNext)
    {
        otIp6AddressToString((const otIp6Address *)&addr->mAddress,address,OT_IP6_ADDRESS_STRING_SIZE);
        if(addr->mAddressOrigin == 1)  //slaac type
            break;
    }
    ipv6->localAddress = (char *)malloc(sizeof(address));
    if(ipv6->localAddress != NULL)
        memcpy(ipv6->localAddress,address,sizeof(address));
    else 
        return ESP_FAIL;

    /* 3. meshLocalAddress */
    otIp6AddressToString((const otIp6Address *)otThreadGetMeshLocalEid(ins),address,OT_IP6_ADDRESS_STRING_SIZE);
    ipv6->meshLocalAddress = (char *)malloc(sizeof(address));
    if(ipv6->meshLocalAddress != NULL)
        memcpy(ipv6->meshLocalAddress,address,sizeof(address));
    else 
        return ESP_FAIL;

    /* 4. meshLocalPrefix */
    otIp6PrefixToString((const otIp6Prefix *)otThreadGetMeshLocalPrefix(ins),prefix,OT_IP6_PREFIX_STRING_SIZE);
    ipv6->meshLocalPrefix = (char *)malloc(sizeof(prefix));
    if(ipv6->meshLocalPrefix != NULL)
        memcpy(ipv6->meshLocalPrefix,prefix,sizeof(prefix));
    else 
        return ESP_FAIL;
    return ESP_OK;
}
esp_err_t get_openthread_network(otInstance *ins,sta_network_t *network)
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
    sprintf(output,"0x%d",otLinkGetPanId(ins));
    network->PANID = (char *)malloc(sizeof(output));
    if(network->PANID != NULL)
        memcpy(network->PANID,output,sizeof(output));
    else 
        return ESP_FAIL;

    /*3. paritionID */
    sprintf(output,"%d",otThreadGetPartitionId(ins));
    network->PartitionID = (char *)malloc(sizeof(output));
    if(network->PartitionID != NULL)
        memcpy(network->PartitionID,output,sizeof(output));
    else 
        return ESP_FAIL;

    /*4. XPANID */
    char xpanid[OT_IP6_PREFIX_STRING_SIZE];
    otIp6PrefixToString((const otIp6Prefix *)otThreadGetExtendedPanId(ins),xpanid,OT_IP6_PREFIX_STRING_SIZE);

    network->XPANID = (char *)malloc(sizeof(xpanid));
    if(network->XPANID != NULL)
        memcpy(network->XPANID,xpanid,sizeof(xpanid));
    else 
        return ESP_FAIL;

    return ESP_OK;
}

esp_err_t get_openthread_ot_info(otInstance *ins,sta_ot_info_t *ot_info)
{
    char output[64] = "";
    /* 1.version */
    sprintf(output,"version %d",otThreadGetVersion());
    ot_info->version = (char *)malloc(sizeof(output));
    if(ot_info->version != NULL)
        memcpy(ot_info->version,output,sizeof(output));
    else 
        return ESP_FAIL;

    /* 2. version_api */
    sprintf(output,"version api %d",otNetDataGetVersion(ins));
    ot_info->version_api = (char *)malloc(sizeof(output));
    if(ot_info->version_api != NULL)
        memcpy(ot_info->version_api,output,sizeof(output));
    else 
        return ESP_FAIL;

    /* 3. PSKc */
    otPskc pskc;
    char pskcbuff[OT_IP6_ADDRESS_STRING_SIZE];
    otThreadGetPskc(ins,&pskc);
    otIp6AddressToString((const otIp6Address *)&pskc,pskcbuff,OT_IP6_ADDRESS_STRING_SIZE);
    sprintf(output,"%s",pskcbuff);
    ot_info->PSKc = (char *)malloc(sizeof(output));
    if(ot_info->PSKc != NULL)
        memcpy(ot_info->PSKc,output,sizeof(output));
    else 
        return ESP_FAIL;
    return ESP_OK;
}

esp_err_t get_openthread_rcp(otInstance *ins,sta_ot_rcp_t *ot_rcp)
{
    char output[64] = "";
    /* 1. channel */
    sprintf(output,"%d",otLinkGetChannel(ins));
    ot_rcp->channel = (char *)malloc(sizeof(output));
    if(ot_rcp->channel != NULL)
        memcpy(ot_rcp->channel,output,sizeof(output));
    else 
        return ESP_FAIL;

    /* 2. state */
    otDeviceRole role = otThreadGetDeviceRole(ins);
    sprintf(output,"%s",otThreadDeviceRoleToString(role));
    ot_rcp->state = (char *)malloc(sizeof(output));
    if(ot_rcp->state != NULL)
        memcpy(ot_rcp->state,output,sizeof(output));
    else 
        return ESP_FAIL;

    /* 3. txPower */
    signed char txPower = 0;
    otThreadGetParentAverageRssi(ins,&txPower);
    sprintf(output,"%d dBm",txPower);
    ot_rcp->txPower = (char *)malloc(sizeof(output));
    if(ot_rcp->txPower != NULL)
        memcpy(ot_rcp->txPower,output,sizeof(output));
    else 
        return ESP_FAIL;

    /* 4. eui */
    otExtAddress *aEui64 = (otExtAddress *)malloc(sizeof(otExtAddress));
    otLinkGetFactoryAssignedIeeeEui64(ins,aEui64);
    char eui[OT_IP6_PREFIX_STRING_SIZE];
    otIp6PrefixToString((const otIp6Prefix *)aEui64,eui,OT_IP6_PREFIX_STRING_SIZE);
    sprintf(output,"%s",eui);
    ot_rcp->EUI64 = (char *)malloc(sizeof(eui));
    if(ot_rcp->EUI64 != NULL)
        memcpy(ot_rcp->EUI64,eui,sizeof(eui));
    else 
        return ESP_FAIL;
    free(aEui64);

    /* 5. rcp Version */
    sprintf(output,"%s",otPlatRadioGetVersionString(ins));
    ot_rcp->version = (char *)malloc(sizeof(output));
    if(ot_rcp->version != NULL)
        memcpy(ot_rcp->version,output,sizeof(output));
    else 
        return ESP_FAIL;
    return ESP_OK;
}

esp_err_t get_openthread_wpan(otInstance *ins,sta_WPAN_t *wpan)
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

    ESP_LOGI(AGREEMENT_TAG,"extended address:%s",extaddr);
    ESP_LOGI(AGREEMENT_TAG,"RLOC:%s",rloc);
    return ESP_OK;
}

esp_err_t get_openthread_status(ot_status_t* thread_status)
{
    /* get the api of openthread */
    otInstance *ins = esp_openthread_get_instance();  
    if(ins == NULL) {
        ESP_LOGI(AGREEMENT_TAG,"fail to get instance!");
        return ESP_FAIL;
    }

    if(thread_status == NULL)
        thread_status = (ot_status_t *) malloc(sizeof(ot_status_t));

    thread_status->ipv6     = (sta_ipv6_t *)    malloc(sizeof(sta_ipv6_t));
    thread_status->network  = (sta_network_t *) malloc(sizeof(sta_network_t));
    thread_status->ot_info  = (sta_ot_info_t *) malloc(sizeof(sta_ot_info_t));
    thread_status->ot_rcp   = (sta_ot_rcp_t *)  malloc(sizeof(sta_ot_rcp_t));
    thread_status->wpan     = (sta_WPAN_t *)    malloc(sizeof(sta_WPAN_t));

    /* get openthread border router information */
    /* ipv6 */
    ESP_ERROR_CHECK(get_openthread_ipv6(ins, thread_status->ipv6));
    /* network */
    ESP_ERROR_CHECK(get_openthread_network(ins,thread_status->network));
    /* ot information */
    ESP_ERROR_CHECK(get_openthread_ot_info(ins,thread_status->ot_info));
    /* rcp */
    ESP_ERROR_CHECK(get_openthread_rcp(ins,thread_status->ot_rcp));
    /* wpan */
    ESP_ERROR_CHECK(get_openthread_wpan(ins,thread_status->wpan));
    /* other */
    ESP_ERROR_CHECK(get_openthread_others(ins));

#if PRINT_LOG == 1
    ESP_LOGI(AGREEMENT_TAG,"<===================== Thread Status =======================>");
    ESP_LOGI(AGREEMENT_TAG,"LinkLocalIp6Address:%s",thread_status->ipv6->linkLocalAddress);
    ESP_LOGI(AGREEMENT_TAG,"LocalAddress:%s",thread_status->ipv6->localAddress);
    ESP_LOGI(AGREEMENT_TAG,"meshLocalAddress:%s",thread_status->ipv6->meshLocalAddress);    
    ESP_LOGI(AGREEMENT_TAG,"meshlocalPrefix:%s",thread_status->ipv6->meshLocalPrefix);
    ESP_LOGI(AGREEMENT_TAG,"NetworkName:%s",thread_status->network->name);    
    ESP_LOGI(AGREEMENT_TAG,"PANID:%s",thread_status->network->PANID);
    ESP_LOGI(AGREEMENT_TAG,"XPANID:%s",thread_status->network->XPANID);
    ESP_LOGI(AGREEMENT_TAG,"PartitionID:%s",thread_status->network->PartitionID);
    ESP_LOGI(AGREEMENT_TAG,"Version:%s",thread_status->ot_info->version);
    ESP_LOGI(AGREEMENT_TAG,"Version API:%s",thread_status->ot_info->version_api);
    ESP_LOGI(AGREEMENT_TAG,"PSKc:%s",thread_status->ot_info->PSKc);
    ESP_LOGI(AGREEMENT_TAG,"channel:%d", thread_status->ot_rcp->channel);
    ESP_LOGI(AGREEMENT_TAG,"Role:%s",thread_status->ot_rcp->state);
    ESP_LOGI(AGREEMENT_TAG,"txPower:%s",thread_status->ot_rcp->txPower);
    ESP_LOGI(AGREEMENT_TAG,"rcp version:%s",thread_status->ot_rcp->version);
    ESP_LOGI(AGREEMENT_TAG,"wpan:%s",thread_status->wpan->service);
    ESP_LOGI(AGREEMENT_TAG,"<===========================================================>");
#endif

    return ESP_OK;
}

/**
 * @brief pack the thread status to the json style 
 * @param msg the ptr of thread_status's intance
 * @return the cjson about thread_status
 */
cJSON * encode_thread_status_Package()
{
    tw_Agreement_t tw = 
    {
        .version =  TW_AGREEMENT_VERSION,
        .content =  NULL
    };

    cJSON* root = cJSON_CreateObject();
    cJSON_AddItemToObject(root, "version", cJSON_CreateString(tw.version));
    
    ot_status_t status; 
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
 * @param agr the ptr of tw_agreement intance
 * @return ESP_OK
 */
esp_err_t decode_thread_status_Package(tw_Agreement_t *agr)
{
    return ESP_OK;
}

/*---------------------------------------------
        scan thread available networks
-----------------------------------------------*/
/**
 * @brief handle active scan result event
 */
network_list_t *g_networkList = NULL;
uint8_t g_avainetwork_id = 0;
uint8_t g_sync_signal = 0;
void build_availableNetworks_list(otActiveScanResult *aResult)
{
    g_avainetwork_id++;
    thread_avai_network_t network;
    char output[32];

    sprintf(output,"%d",g_avainetwork_id);
    network.id = (char *)malloc(strlen(output)+1);
    memcpy(network.id,output,strlen(output)+1);

    network.network_name   = (char *)malloc(sizeof(aResult->mNetworkName.m8));

    m8type_to_string(aResult->mExtendedPanId.m8,output);
    network.extended_PANID = (char *)malloc(strlen(output)+1);
    
    if(network.network_name && network.extended_PANID && aResult->mDiscover)
    { 
       memcpy(network.network_name, aResult->mNetworkName.m8,sizeof(aResult->mNetworkName.m8));
       memcpy(network.extended_PANID, output,strlen(output)+1);
    }
    sprintf(output,"0x%04x",aResult->mPanId);
    network.PANID = (char *)malloc(strlen(output)+1);
    memcpy(network.PANID,output,strlen(output)+1);

    m8type_to_string(aResult->mExtAddress.m8,output);
    network.extAddress = (char *)malloc(strlen(output)+1);
    memcpy(network.extAddress,output,strlen(output)+1);

    sprintf(output,"%2d",aResult->mChannel);
    network.channel = (char *)malloc(strlen(output)+1);
    memcpy(network.channel,output,strlen(output)+1);

    sprintf(output,"%3d",aResult->mRssi);
    network.Rssi = (char *)malloc(strlen(output)+1);
    memcpy(network.Rssi,output,strlen(output)+1);

    sprintf(output,"%3d",aResult->mLqi);
    network.LQI = (char *)malloc(strlen(output)+1);
    memcpy(network.LQI,output,strlen(output)+1);

    append_avai_thread_networks_list(g_networkList,network);
    
#if PRINT_LOG == 1
    ESP_LOGI(AGREEMENT_TAG,"<==================== Thread Discover ======================>");
    ESP_LOGI(AGREEMENT_TAG,"id:%s",network.id);
    ESP_LOGI(AGREEMENT_TAG,"network:%s",network.network_name);
    ESP_LOGI(AGREEMENT_TAG,"extended_PANID:%s",network.extended_PANID);
    ESP_LOGI(AGREEMENT_TAG,"PANID:%s",network.PANID);      
    ESP_LOGI(AGREEMENT_TAG,"macAddress:%s",network.extAddress);    
    ESP_LOGI(AGREEMENT_TAG,"channel:%s", network.channel);
    ESP_LOGI(AGREEMENT_TAG,"Rssi:%s",network.Rssi);
    ESP_LOGI(AGREEMENT_TAG,"LQI:%s",network.LQI);
    ESP_LOGI(AGREEMENT_TAG,"<==========================================================>");
#endif
    return;
}
void HandleActiveScanEvent(otActiveScanResult *aResult,void *aContext)
{
    if((aResult) == NULL) {
        g_sync_signal = 1;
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
cJSON * encode_avai_thread_networks_Package()
{
    tw_Agreement_t tw = 
    {
        .version =  TW_AGREEMENT_VERSION,
        .content =  NULL,
    };

    cJSON* root = cJSON_CreateObject();
    cJSON_AddItemToObject(root, "version", cJSON_CreateString(tw.version));

    destroy_avai_thread_networks_list(g_networkList);

    g_networkList = (network_list_t *)malloc(sizeof(network_list_t));;
    g_avainetwork_id = 0;
    
    init_avai_thread_networks_list(g_networkList);

    get_openthread_available_networks();
    while(g_sync_signal == 0) {};
    g_sync_signal = 0;

    if(g_networkList == NULL)
        return root;

    g_networkList = g_networkList->next;  //skip head node

    cJSON *networks = cJSON_CreateArray();
    while(g_networkList!=NULL)
    {
        cJSON * node = avai_network_struct_convert2_json(g_networkList->network);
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
 * @param agr the ptr of tw_agreement intance
 * @return ESP_OK
 */
esp_err_t decode_avai_thread_networks_Package(tw_Agreement_t *agr)
{
    return ESP_OK;
}

