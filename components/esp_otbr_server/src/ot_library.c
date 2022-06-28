#include "ot_library.h"
#include "malloc.h"
#include "esp_log.h"

const char *OT_LIBRARY_TAG="ot_library";

/*-----------------------------------------------------------
    define method for parse between json and struct 
------------------------------------------------------------*/
/* ---------- struct member pointer to json item ---------- */
/* function: init json */
#define STRUCT_MBPTR_INIT_JSON(child_json, to_json, child_struct, from_struct, type, _pointer) \
    type *child_struct = ((from_struct)->_pointer); \
    cJSON *child_json = cJSON_CreateObject(); \
    if (child_json) cJSON_AddItemToObject(to_json, #_pointer, child_json);

#define struct_mbptr_init_jsonItem(child_json, to_json, child_struct, from_struct, type, pointer) \
    STRUCT_MBPTR_INIT_JSON(child_json, to_json, child_struct, from_struct, type, pointer)
/* function: add json item */
#define JSON_ADD_STRING_OBJECT(to_json, from_struct, _element) \
    cJSON_AddStringToObject(to_json, #_element, (from_struct)->_element);

#define JSON_SET_BASIC_ELEMENT(to_json, from_struct, _element) \
    JSON_ADD_STRING_OBJECT(to_json, from_struct, _element)

#define jsonItem_set_basic_element(to_json, from_struct, element) \
    JSON_SET_BASIC_ELEMENT(to_json, from_struct, element)
/* ---------- json item to struct member pointer---------- */
cJSON *cj_temp = NULL;
/* function: parse json item */
#define JSON_ITEM_CONVERT_STRUCT_MBPTR(to_struct, from_json, _item, _element) \
    cj_temp = cJSON_GetObjectItem(from_json, #_item); \
    cj_temp = cJSON_GetObjectItem(cj_temp, #_element); \
    (to_struct)->_item->_element = (char *) malloc(strlen(cj_temp->valuestring)+1);\
    if (cj_temp && (to_struct)->_item->_element) memcpy((to_struct)->_item->_element, cj_temp->valuestring,strlen(cj_temp->valuestring)+1);

#define jsonItem_convert_struct_mbptr(to_struct, from_json, _item, _element) \
    JSON_ITEM_CONVERT_STRUCT_MBPTR(to_struct, from_json, _item, _element) 

/* function: parse json element */
#define STRUCT_MBPTR_SET_JSON_ELEMENT_VALUE(to_struct, from_json, _element) \
    cj_temp = cJSON_GetObjectItem(from_json, #_element); \
    (to_struct)->_element = (char *)malloc(strlen(cj_temp->valuestring)+1);\
    if (cj_temp && (to_struct)->_element) memcpy((to_struct)->_element, cj_temp->valuestring,strlen(cj_temp->valuestring)+1);

#define JSON_ELEMENT_CONVERT_STRUCT_MBPTR(to_struct, from_json, _element) \
    STRUCT_MBPTR_SET_JSON_ELEMENT_VALUE(to_struct, from_json, _element)

#define json_element_convert_struct_mbptr(to_struct, from_json, element) \
    JSON_ELEMENT_CONVERT_STRUCT_MBPTR(to_struct, from_json, element)
/* ----------------------------------------------------- */

/**
 * @brief initialize openthread's stutus message, user can openthread's stutus by 
 *        modifying the instance of openthread's the ipv6, network, ot_info, ot_rcp and wpan
 * @param thread_status is a ptr of ot_status_t,which will be send to client 
 * @return ESP_OK:
 * @return ESP_FAIL: 
 */
esp_err_t init_default_ot_status(ot_status_t* thread_status)
{   
    /*create a instance of ipv6 information to initialize thread status */
    sta_ipv6_t thread_sta_ipv6 = 
    {
        .linkLocalAddress   =   "fe80:0:0:0:c0ff:49e6:7b11:1f06",
        .localAddress       =   "fd31:aa70:1501:1:5cb1:59a1:a77e:f9e2",
        .meshLocalAddress   =   "fd67:802d:60fe:7cbf:305b:2026:c9de:7899",
        .meshLocalPrefix    =   "fd67:802d:60fe:7cbf"
    };
     /*create a instance of network information to initialize thread status */
    sta_network_t thread_sta_network = 
    {
        .name           =   "openThread-9968",
        .PANID          =   "0x9968",
        .PartitionID    =   "1392126155",
        .XPANID         =   "e0de3816c37b1327",
    };
     /*create a instance of openthread information to initialize thread status */
    sta_ot_info_t thread_sta_ot_info =
    {
        .version        =   "OT/fe148e613c",
        .version_api    =   "203",
        .PSKc           =   "5df81cd18ffcd000b4af77bbda7123ee"
    };
     /*create a instance of rcp information to initialize thread status */
    sta_ot_rcp_t thread_sta_ot_rcp =
    {
        .channel    =   "17",
        .EUI64      =   "f4ce36d401529277",
        .state      =   "router",
        .txPower    =   "0 dBm",
        .version    =   "OT/16555d1"
    };
     /*create a instance of wpan information to initialize thread status */
    sta_WPAN_t thread_sta_wpan =
    {
        .service    =   "associated"
    };

    thread_status->ipv6 = (sta_ipv6_t *)malloc(sizeof(thread_sta_ipv6));
    if(thread_status->ipv6 != NULL)
        memcpy(thread_status->ipv6, &thread_sta_ipv6, sizeof(thread_sta_ipv6));
    else
        return ESP_FAIL;
    
    thread_status->network = (sta_network_t*)malloc(sizeof(thread_sta_network));
    if (thread_status->network != NULL)
        memcpy(thread_status->network, &thread_sta_network, sizeof(thread_sta_network));
    else
        return ESP_FAIL;

    thread_status->ot_info = (sta_ot_info_t*)malloc(sizeof(thread_sta_ot_info));
    if (thread_status->ot_info != NULL)
        memcpy(thread_status->ot_info, &thread_sta_ot_info, sizeof(thread_sta_ot_info));
    else
        return ESP_FAIL;

    thread_status->ot_rcp = (sta_ot_rcp_t*)malloc(sizeof(thread_sta_ot_rcp));
    if (thread_status->ot_rcp != NULL)
        memcpy(thread_status->ot_rcp, &thread_sta_ot_rcp, sizeof(thread_sta_ot_rcp));
    else
        return ESP_FAIL;

    thread_status->wpan = (sta_WPAN_t*)malloc(sizeof(thread_sta_wpan));
    if (thread_status->wpan != NULL)
        memcpy(thread_status->wpan, &thread_sta_wpan, sizeof(thread_sta_wpan));
    else
        return ESP_FAIL;
        
    return ESP_OK;
}


esp_err_t update_ot_status(ot_status_t* thread_status)
{
    return ESP_OK;
}

/**
 * @brief convert the struct of openthread status to json type
 * @param status a pointer of thread_avai_network_t, whichi points to the address of a status's instance 
 * @return thread_avai_network_t struct  for @param root
 * @note the @param status  is created by malloc , which requires to fee  
 */
cJSON * ot_status_struct_convert2_json(ot_status_t *status)
{
    cJSON *root = cJSON_CreateObject();

    struct_mbptr_init_jsonItem(json_ipv6,root,struct_ipv6,status,sta_ipv6_t,ipv6);
    jsonItem_set_basic_element(json_ipv6,struct_ipv6,linkLocalAddress);
    jsonItem_set_basic_element(json_ipv6,struct_ipv6,localAddress);
    jsonItem_set_basic_element(json_ipv6,struct_ipv6,meshLocalAddress);
    jsonItem_set_basic_element(json_ipv6,struct_ipv6,meshLocalPrefix);

    struct_mbptr_init_jsonItem(json_network,root,struct_network,status,sta_network_t,network);
    jsonItem_set_basic_element(json_network,struct_network,name);
    jsonItem_set_basic_element(json_network,struct_network,PANID);
    jsonItem_set_basic_element(json_network,struct_network,PartitionID);
    jsonItem_set_basic_element(json_network,struct_network,XPANID);

    struct_mbptr_init_jsonItem(json_ot_info,root,struct_ot_info,status,sta_ot_info_t,ot_info);
    jsonItem_set_basic_element(json_ot_info,struct_ot_info,version);
    jsonItem_set_basic_element(json_ot_info,struct_ot_info,version_api);
    jsonItem_set_basic_element(json_ot_info,struct_ot_info,PSKc);

    struct_mbptr_init_jsonItem(json_ot_rcp,root,struct_ot_rcp,status,sta_ot_rcp_t,ot_rcp);
    jsonItem_set_basic_element(json_ot_rcp,struct_ot_rcp,channel);
    jsonItem_set_basic_element(json_ot_rcp,struct_ot_rcp,state);
    jsonItem_set_basic_element(json_ot_rcp,struct_ot_rcp,EUI64);
    jsonItem_set_basic_element(json_ot_rcp,struct_ot_rcp,txPower);
    jsonItem_set_basic_element(json_ot_rcp,struct_ot_rcp,version);

    struct_mbptr_init_jsonItem(json_wpan,root,struct_wpan,status,sta_WPAN_t,wpan);
    jsonItem_set_basic_element(json_wpan,struct_wpan,service);

    return root;
}

/**
 * @brief convert the json type of openthread status to struct
 * @param root the json message of openthread status
 * @return ot_status_t struct  for @param root
 * @note the return value is created by malloc , which requires to fee  
 */
ot_status_t *ot_status_json_convert2_struct(cJSON* root)
{
    ot_status_t *status = (ot_status_t *)   malloc(sizeof(ot_status_t));
    status->ipv6        = (sta_ipv6_t *)    malloc(sizeof(sta_ipv6_t));
    status->network     = (sta_network_t *) malloc(sizeof(sta_network_t));
    status->ot_info     = (sta_ot_info_t *) malloc(sizeof(sta_ot_info_t));
    status->ot_rcp      = (sta_ot_rcp_t *)  malloc(sizeof(sta_ot_rcp_t));
    status->wpan        = (sta_WPAN_t *)    malloc(sizeof(sta_WPAN_t));

    if(!status->ipv6 || !status->network || !status->ot_info || !status->ot_rcp || !status->wpan)
        return NULL;

    jsonItem_convert_struct_mbptr(status, root, ipv6, linkLocalAddress);
    jsonItem_convert_struct_mbptr(status, root, ipv6, localAddress);
    jsonItem_convert_struct_mbptr(status, root, ipv6, meshLocalAddress);
    jsonItem_convert_struct_mbptr(status, root, ipv6, meshLocalPrefix);

    jsonItem_convert_struct_mbptr(status, root, network, name);
    jsonItem_convert_struct_mbptr(status, root, network, PANID);
    jsonItem_convert_struct_mbptr(status, root, network, PartitionID);
    jsonItem_convert_struct_mbptr(status, root, network, XPANID);

    jsonItem_convert_struct_mbptr(status, root, ot_info, version);
    jsonItem_convert_struct_mbptr(status, root, ot_info, version_api);
    jsonItem_convert_struct_mbptr(status, root, ot_info, PSKc);

    jsonItem_convert_struct_mbptr(status, root, ot_rcp, channel);
    jsonItem_convert_struct_mbptr(status, root, ot_rcp, state);
    jsonItem_convert_struct_mbptr(status, root, ot_rcp, EUI64);
    jsonItem_convert_struct_mbptr(status, root, ot_rcp, txPower);
    jsonItem_convert_struct_mbptr(status, root, ot_rcp, version);

    jsonItem_convert_struct_mbptr(status, root, wpan, service);

    return status;
}

/**
 * @brief free the memory of thread status object
 * @param thread_status is a ptr of ot_status_t
 */
void free_ot_status(ot_status_t* status)
{
    free(status->ipv6->linkLocalAddress);
    free(status->ipv6->localAddress);
    free(status->ipv6->meshLocalAddress);
    free(status->ipv6->meshLocalPrefix);
    free(status->ipv6);

    free(status->network->name);
    free(status->network->PANID);
    free(status->network->PartitionID);
    free(status->network->XPANID);
    free(status->network);

    free(status->ot_info->version);
    free(status->ot_info->version_api);
    free(status->ot_info->PSKc);
    free(status->ot_info);

    free(status->ot_rcp->channel);
    free(status->ot_rcp->EUI64);
    free(status->ot_rcp->state);
    free(status->ot_rcp->txPower);
    free(status->ot_rcp->version);
    free(status->ot_rcp);

    free(status->wpan->service);
    free(status->wpan);
}

/*---------------------------------------------
        Scan Thread netWork
-----------------------------------------------*/
/* an instance of thread_avai_network_t*/
thread_avai_network_t default_avai_network=
{
    .id                 =   "1",
    .network_name       =   "openthread-1",
    .extended_PANID     =   "0x8989",
    .PANID              =   "0x1234",
    .extAddress        =   "F58912273A4C0341",
    .channel            =   "12",
    .Rssi                =   "-26",
    .LQI                =   "0"

};

/**
 * @brief convert the struct of openthread availabel network to json type
 * @param network a pointer of thread_avai_network_t, whichi points to the address of a availabel network's instance 
 * @return thread_avai_network_t struct  for @param root
 * @note the @param network  is created by malloc , which requires to fee  
 */
cJSON * avai_network_struct_convert2_json(thread_avai_network_t *network)
{
    cJSON *root = cJSON_CreateObject();

    jsonItem_set_basic_element(root,network,id);
    jsonItem_set_basic_element(root,network,network_name);
    jsonItem_set_basic_element(root,network,extended_PANID);
    jsonItem_set_basic_element(root,network,PANID);
    jsonItem_set_basic_element(root,network,extAddress);
    jsonItem_set_basic_element(root,network,channel);
    jsonItem_set_basic_element(root,network,Rssi);
    jsonItem_set_basic_element(root,network,LQI);

    return root;
}


/**
 * @brief convert the json type of openthread availabel network to struct
 * @param root the json message of openthread availabel network
 * @return thread_avai_network_t struct  for @param root
 * @note the return value is created by malloc , which requires to fee  
 */
thread_avai_network_t *avai_network_json_convert2_struct(cJSON* root)
{
    thread_avai_network_t *network = (thread_avai_network_t *)   malloc(sizeof(thread_avai_network_t));
    if(!network) return NULL;
        
    json_element_convert_struct_mbptr(network,root,id);
    json_element_convert_struct_mbptr(network,root,network_name);
    json_element_convert_struct_mbptr(network,root,extended_PANID);
    json_element_convert_struct_mbptr(network,root,PANID);
    json_element_convert_struct_mbptr(network,root,extAddress);
    json_element_convert_struct_mbptr(network,root,channel);
    json_element_convert_struct_mbptr(network,root,Rssi);
    json_element_convert_struct_mbptr(network,root,LQI);
    
    return network;
}

/**
 * @brief initalize the list of available thread network
 * @param list is a ptr of network_list_t, which record the avai_networks
 * @return ESP_OK : succeed to initialize
 * @return ESP_FAIL : fial to initialize
 * @note the ptr of list needs to malloc memeory before this
 */
esp_err_t init_avai_thread_networks_list(network_list_t* list)
{
    // if(list == NULL)
    //      list = (network_list_t *)malloc(sizeof(network_list_t));
    list->next = NULL;
    list->network = (thread_avai_network_t*)malloc(sizeof(thread_avai_network_t));
    if (list->network == NULL)
        return ESP_FAIL;
    return ESP_OK;
}
/**
 * @brief append  available thread network to networksList
 * @param list is a ptr of network_list_t, which record the avai_networks
 * @param network is a instance of thread_avai_network_t, which will add to list
 * @return ESP_OK : succeed to add
 * @return ESP_FAIL : fial to add
 */
esp_err_t append_avai_thread_networks_list(network_list_t* list, thread_avai_network_t network)
{
    if (list == NULL)
    {
        ESP_LOGI(OT_LIBRARY_TAG,"available network list is NULL");
        return ESP_FAIL;
    }
    network_list_t* head = list;
    while (head != NULL && head->next != NULL)
    {
        head = head->next;
    }
    network_list_t* node = (network_list_t*)malloc(sizeof(network_list_t));
    if (node != NULL)
    {
        node->next = NULL;
        node->network = (thread_avai_network_t*)malloc(sizeof(network));
        if (node->network != NULL)
            memcpy(node->network, &network, sizeof(network));
        else
        {
            ESP_LOGI(OT_LIBRARY_TAG,"create node network fail!");
            return ESP_FAIL;
        }
        head->next = node;
    }
    else
    {
        ESP_LOGI(OT_LIBRARY_TAG,"create networklsit node fail!");
        return ESP_FAIL;
    }
       
    
    return ESP_OK;
}
/**
 * @brief destroy  available thread network to networksList, free memory
 * @param list is a ptr of network_list_t, which record the avai_networks
 * @return 
 */
void destroy_avai_thread_networks_list(network_list_t* list)
{
    if(list == NULL)
        return;
    network_list_t* pre = list;
    network_list_t* next = list->next;
    while (next != NULL)
    {
        free(pre);
        pre = next;
        next = pre->next;
    }
    free(pre); //delete the end node
    return;
}

void free_avai_network(thread_avai_network_t *network)
{
    free(network->id);
    free(network->network_name);
    free(network->extended_PANID);
    free(network->PANID);
    free(network->extAddress);
    free(network->channel);
    free(network->Rssi);
    free(network->LQI);

}




