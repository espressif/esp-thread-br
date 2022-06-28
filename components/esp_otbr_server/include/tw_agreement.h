#ifndef _TW_AGREEMENT_H_
#define _TW_AGREEMENT_H_

#include "ot_library.h"

// define the version of tw_agreement
#define TW_AGREEMENT_VERSION "v1.0.0"
// convert variable name to string
#define VARIABLE_NAME(name) (#name)

// define number of server function
typedef enum CONTENT_FUNCTION
{
    TW_Scan,
    TW_Status,
    TW_Search,
    TW_Form,
    TW_Settings,
    TW_Topology
}content_function_m;

// define tw_agrement struct
typedef struct tw_agreement
{
    char version[7];
    char *content;

}tw_Agreement_t;  

esp_err_t init_tw_agreement(ot_status_t *status,network_list_t* list);
void free_tw_agreement(ot_status_t* thread_status,network_list_t* list);

cJSON * encode_thread_status_Package(void);
esp_err_t decode_thread_status_Package(tw_Agreement_t *arg);

cJSON * encode_avai_thread_networks_Package(void);
esp_err_t decode_avai_thread_networks_Package(tw_Agreement_t *arg);
#endif