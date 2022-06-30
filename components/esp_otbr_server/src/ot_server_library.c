#include "ot_server_library.h"
#include "malloc.h"
#include "stdio.h"
#include "stdlib.h"
#include "stdint.h"
#include "string.h"

#include "esp_log.h"
#include "esp_check.h"
#include "esp_err.h"

#define LIBRARY_TAG "ot_server_library"

// convert variable name to string
#define VARIABLE_NAME(name) (#name)

/* ----------------------------------------------------- */
/*--------------------------------------------------------
                usual method
---------------------------------------------------------*/
/**
 * @brief convert uint8_t m[8] to string
 * @param m8  [input]
 * @param str [output]
 */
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

/**
 * @brief convert char str[16] to uint8_t m[8]
 * @param str [input]
 * @param m8  [ouput]
 */
esp_err_t string_to_m8type(char str[],uint8_t m8[])
{
    for(int i=0,j=0;j<8;i+=2,j++)
    {
        m8[j] = 0;
        if(str[i] >= '0' && str[i]<= '9')
            m8[j] = (str[i] - '0') << 4;
        else if(str[i] >= 'a' && str[i] <= 'f')
            m8[j] = (str[i] - 'a' + 10) << 4;
        else if(str[i] >= 'A' && str[i] <= 'F')
            m8[j] = (str[i] - 'A' + 10) << 4;
        else return ESP_FAIL;
        
        if(str[i+1] >= '0' && str[i+1]<= '9')
            m8[j] = (m8[j]&0xf0) | ((str[i+1] -'0')&0x0f);
        else if(str[i+1] >= 'a' && str[i+1] <= 'f')
             m8[j] = (m8[j]&0xf0) | ((str[i+1] +10 -'0')&0x0f);
        else if(str[i+1] >= 'A' && str[i+1] <= 'F')
             m8[j] = (m8[j]&0xf0) | ((str[i+1] +10 -'A')&0x0f);
        else return ESP_FAIL;
        
    }
    return ESP_OK;
}

/**
 * @brief initialize openthread's stutus message, user can openthread's stutus by 
 *        modifying the instance of openthread's the ipv6, network, ot_info, ot_rcp and wpan
 * @param thread_status is a ptr of ot_status_t,which will be send to client 
 * @return ESP_OK:
 * @return ESP_FAIL: 
 */
esp_err_t init_default_ot_status(openthread_status_t* thread_status)
{   
    /*create a instance of ipv6 information to initialize thread status */

    /*create a instance of network information to initialize thread status */

    /*create a instance of openthread information to initialize thread status */

    /*create a instance of rcp information to initialize thread status */

    /*create a instance of wpan information to initialize thread status */
        
    return ESP_OK;
}


esp_err_t update_ot_status(openthread_status_t* thread_status)
{
    return ESP_OK;
}

/**
 * @brief convert the struct of openthread status to json type
 * @param status a pointer of thread_avai_network_t, whichi points to the address of a status's instance 
 * @return thread_avai_network_t struct  for @param root
 * @note the @param status  is created by malloc , which requires to fee  
 */

#define CREATE_JSON_CHILD_TIEM(child_json, to_json, from_struct, type, element)                     \
    cJSON *child_json = cJSON_CreateObject();                                                       \
    if (child_json) cJSON_AddItemToObject(to_json, #element, child_json);

cJSON * ot_status_struct_convert2_json(openthread_status_t *status)
{
    cJSON *root = cJSON_CreateObject();

    CREATE_JSON_CHILD_TIEM(json_ipv6, root, status, thread_ipv6_status_t, ipv6);
    char address[OT_IP6_ADDRESS_STRING_SIZE];
    char prefix[OT_IP6_PREFIX_STRING_SIZE];
    otIp6AddressToString((const otIp6Address *)&status->ipv6.link_local_address,address,OT_IP6_ADDRESS_STRING_SIZE);
    cJSON_AddStringToObject(json_ipv6,"link_local_address",address);

    otIp6AddressToString((const otIp6Address *)&status->ipv6.local_address,address,OT_IP6_ADDRESS_STRING_SIZE);
    cJSON_AddStringToObject(json_ipv6,"local_address",address);

    otIp6AddressToString((const otIp6Address *)&status->ipv6.mesh_local_address,address,OT_IP6_ADDRESS_STRING_SIZE);
    cJSON_AddStringToObject(json_ipv6,"mesh_local_address",address);

    otIp6PrefixToString((const otIp6Prefix *)&status->ipv6.mesh_local_prefix,prefix,OT_IP6_PREFIX_STRING_SIZE);
    cJSON_AddStringToObject(json_ipv6,"mesh_local_prefix",prefix);

    char format[64];
    CREATE_JSON_CHILD_TIEM(json_network, root, status, thread_network_status_t, network);
    cJSON_AddStringToObject(json_network,"name",status->network.name);
    sprintf(format,"0x%x",status->network.panid);cJSON_AddStringToObject(json_network,"panid",format);
    sprintf(format,"%d",status->network.partition_id);cJSON_AddStringToObject(json_network,"partition_id",format);
    otIp6PrefixToString((const otIp6Prefix *)&status->network.xpanid,prefix,OT_IP6_PREFIX_STRING_SIZE);
    cJSON_AddStringToObject(json_network,"xpanid",prefix);

    CREATE_JSON_CHILD_TIEM(json_info, root, status, thread_information_status_t, information);
    sprintf(format,"%d",status->information.version);cJSON_AddStringToObject(json_info,"version",format);
    sprintf(format,"%d",status->information.version_api);cJSON_AddStringToObject(json_info,"version_api",format);
    otIp6AddressToString((const otIp6Address *)&status->information.PSKc,address,OT_IP6_ADDRESS_STRING_SIZE);
    cJSON_AddStringToObject(json_info,"PSKc",address);

    CREATE_JSON_CHILD_TIEM(json_rcp, root, status, thread_rcp_status_t, rcp);
    sprintf(format,"%d",status->rcp.channel);cJSON_AddStringToObject(json_rcp,"channel",format);
    cJSON_AddStringToObject(json_rcp,"state", otThreadDeviceRoleToString(status->rcp.state));
    otIp6AddressToString((const otIp6Address *)&status->rcp.EUI64,address,OT_IP6_ADDRESS_STRING_SIZE);
    cJSON_AddStringToObject(json_rcp,"EUI64",address);
    sprintf(format,"%d",status->rcp.txPower);cJSON_AddStringToObject(json_rcp,"txPower",format);
    cJSON_AddStringToObject(json_rcp,"version",status->rcp.version);

    CREATE_JSON_CHILD_TIEM(json_wpan, root, status, thread_wpan_status_t, wpan);
    cJSON_AddStringToObject(json_wpan,"service",status->wpan.service);

    return root;
}

/**
 * @brief convert the json type of openthread status to struct
 * @param root the json message of openthread status
 * @return ot_status_t struct  for @param root
 * @note the return value is created by malloc , which requires to fee  
 */
openthread_status_t *ot_status_json_convert2_struct(cJSON* root)
{
    openthread_status_t *status = NULL;

    return status;
}

/**
 * @brief free the memory of thread status object
 * @param thread_status is a ptr of ot_status_t
 */
void free_ot_status(openthread_status_t* status)
{
    free(status->network.name);    //malloc
    free(status->rcp.version);
    free(status->wpan.service);
}

/*---------------------------------------------
        Scan Thread netWork
-----------------------------------------------*/
/* an instance of thread_avai_network_t*/
// thread_network_information_t default_avai_network=
// {
//     .id                     =   1,
//     .NetworkName.m8         =   "openthread-1",
//     .ExtendedPanId.m8       =   "12345678",
//     .PanId                  =   1234,
//     .ExtAddress.m8          =   "12345678",
//     .Channel                =   12,
//     .Rssi                   =   -26,
//     .LQI                    =   0,
// };
/**
 * @brief convert the struct of openthread availabel network to json type
 * @param network a pointer of thread_avai_network_t, whichi points to the address of a availabel network's instance 
 * @return thread_avai_network_t struct  for @param root
 * @note the @param network  is created by malloc , which requires to fee  
 */
cJSON * network_struct_convert2_json(thread_network_information_t *network)
{
    cJSON *root = cJSON_CreateObject();

    char format[64];
    sprintf(format,"%d",network->id);
    cJSON_AddStringToObject(root,"id",format);
    cJSON_AddStringToObject(root,"NetworkName",network->NetworkName.m8);

    m8type_to_string(network->ExtendedPanId.m8,format);
    cJSON_AddStringToObject(root,"ExtendedPanId",format);

    sprintf(format,"0x%04x",network->PanId);
    cJSON_AddStringToObject(root,"PanId",format);

    m8type_to_string(network->ExtAddress.m8,format);
    cJSON_AddStringToObject(root,"ExtAddress",format);

    sprintf(format,"%d",network->Channel);
    cJSON_AddStringToObject(root,"Channel",format);

    sprintf(format,"%d",network->Rssi);
    cJSON_AddStringToObject(root,"Rssi",format);

    sprintf(format,"%d",network->LQI);
    cJSON_AddStringToObject(root,"LQI",format);

    return root;
}


/**
 * @brief convert the json type of openthread availabel network to struct
 * @param root the json message of openthread availabel network
 * @return thread_avai_network_t struct  for @param root
 * @note the return value is created by malloc , which requires to fee  
 */

thread_network_information_t network_json_convert2_struct(cJSON* root)
{
    thread_network_information_t network;
    
    cJSON *temp = cJSON_GetObjectItem(root, "id");
    network.id = temp->valueint;

    temp = cJSON_GetObjectItem(root, "NetworkName");
    memcpy(network.NetworkName.m8,temp->valuestring,strlen(temp->valuestring)+1);

    temp = cJSON_GetObjectItem(root, "ExtendedPanId");
    esp_err_t err = string_to_m8type(temp->valuestring, network.ExtendedPanId.m8);
    if(err != ESP_OK) {
        ESP_LOGI(LIBRARY_TAG,"fail to convert ExtendedPanId!");
        return network;
    }
    temp = cJSON_GetObjectItem(root, "ExtAddress");
    err = string_to_m8type(temp->valuestring, network.ExtAddress.m8);
    if(err != ESP_OK) {
        ESP_LOGI(LIBRARY_TAG,"fail to convert ExtAddress!");
        return network;
    }

    temp = cJSON_GetObjectItem(root, "PanId");
    network.PanId = temp->valueint;

    temp = cJSON_GetObjectItem(root, "Channel");
    network.Channel = temp->valueint;

    temp = cJSON_GetObjectItem(root, "Rssi");
    network.Rssi = temp->valueint;

    temp = cJSON_GetObjectItem(root, "LQI");
    network.LQI = temp->valueint;
    
    return network;
}

/**
 * @brief initalize the list of available thread network
 * @param list is a ptr of network_list_t, which record the avai_networks
 * @return ESP_OK : succeed to initialize
 * @return ESP_FAIL : fial to initialize
 * @note the ptr of list needs to malloc memeory before this
 */
esp_err_t init_available_thread_networks_list(thread_network_list_t* list)
{
    list->next = NULL;
    list->network = (thread_network_information_t *)malloc(sizeof(thread_network_information_t));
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
esp_err_t append_available_thread_networks_list(thread_network_list_t* list, thread_network_information_t network)
{
    if (list == NULL)
    {
        ESP_LOGI(LIBRARY_TAG,"available network list is NULL");
        return ESP_FAIL;
    }
    thread_network_list_t* head = list;
    while (head != NULL && head->next != NULL)
    {
        head = head->next;
    }
    thread_network_list_t* node = (thread_network_list_t*)malloc(sizeof(thread_network_list_t));
    if (node != NULL)
    {
        node->next = NULL;
        node->network = (thread_network_information_t *)malloc(sizeof(thread_network_information_t));
        if (node->network != NULL)
            memcpy(node->network, &network, sizeof(network));
        else
        {
            ESP_LOGI(LIBRARY_TAG,"create node network fail!");
            return ESP_FAIL;
        }
        head->next = node;
    }
    else
    {
        ESP_LOGI(LIBRARY_TAG,"create networklsit node fail!");
        return ESP_FAIL;
    }
    
    return ESP_OK;
}
/**
 * @brief destroy  available thread network to networksList, free memory
 * @param list is a ptr of network_list_t, which record the avai_networks
 * @return 
 */
void destroy_available_thread_networks_list(thread_network_list_t* list)
{
    if(list == NULL)
        return;
    thread_network_list_t* pre = list;
    thread_network_list_t* next = list->next;
    while (next != NULL)
    {
        free(pre);
        pre = next;
        next = pre->next;
    }
    free(pre); //delete the end node
    return;
}

void free_available_network(thread_network_information_t *network)
{
    free(network);
}




