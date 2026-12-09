/*
 * SPDX-FileCopyrightText: 2022 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#ifdef __cplusplus
extern "C" {
#endif

#include "cJSON.h"
#include "esp_br_web_base.h"
#include "esp_http_server.h"
#include "openthread/error.h"

/**
 * @brief Initialize web API semaphores. Must be called once before handling any HTTP requests.
 */
void esp_br_web_api_init(void);

/**
 * @brief REST API semantic version, the single source of truth for this component's REST API version.
 *
 * Bump this value, and openapi.yaml's `info.version`, together whenever a REST endpoint is added, removed,
 * or changed, following semver:
 *   - MAJOR: an incompatible API change.
 *   - MINOR: backward-compatible functionality added.
 *   - PATCH: a backward-compatible bug fix.
 * Record the change in ../CHANGELOG.md.
 *
 * `tools/ci/check_rest_api_version_sync.py` enforces that this value and openapi.yaml's `info.version`
 * stay in sync.
 */
#define ESP_OT_REST_API_VERSION "2.0.1"

/**
 * @brief ot-br-posix REST API version that the Thread REST surface of this component is compatible with.
 *
 * `/.well-known/thread/br-rest` is the discovery path defined by ot-br-posix, and clients compare the version
 * it reports with ot-br-posix REST API versions to detect behavior (for example, pending datasets are registered
 * with the leader from 0.6.0). That path therefore reports this value. `ESP_OT_REST_API_VERSION` is versioned
 * independently and is reported by `/.well-known/thread/esp-br-rest`.
 *
 * Bump this value only when the Thread REST surface is aligned with a newer ot-br-posix REST API version.
 */
#define ESP_OT_REST_API_OTBR_COMPAT_VERSION "0.6.0"

/** Internal Thread REST contract between the HTTP and OpenThread layers. */
typedef struct {
    httpd_method_t method;
    const char *path;
    const char *body;
    const char *accept;
    const char *content_type;
    const char *if_none_match;
    const cJSON *query;
} esp_br_thread_rest_request_t;

typedef struct {
    int status;
    cJSON *json; /* Caller owns the response JSON and text. */
    char *text;
    const char *content_type;
    const char *detail;
    bool reset;
} esp_br_thread_rest_response_t;

esp_err_t esp_br_thread_rest_init(void);
void esp_br_thread_rest_request(const esp_br_thread_rest_request_t *request, esp_br_thread_rest_response_t *response);

/*---------------------------------------------------------------------
            ESP Thread Border Router Wer Server REST API
----------------------------------------------------------------------*/
/* HTTP GET */
#define ESP_OT_REST_API_WELL_KNOWN_ESP_BR_REST_PATH "/.well-known/thread/esp-br-rest"
#define ESP_OT_REST_API_DIAGNOSTICS_PATH "/diagnostics"
#define ESP_OT_REST_API_NODE_PATH "/node"
#define ESP_OT_REST_API_NODE_RLOC_PATH "/node/rloc"
#define ESP_OT_REST_API_NODE_RLOC16_PATH "/node/rloc16"
#define ESP_OT_REST_API_NODE_STATE_PATH "/node/state"
#define ESP_OT_REST_API_NODE_EXTADDRESS_PATH "/node/ext-address"
#define ESP_OT_REST_API_NODE_NETWORKNAME_PATH "/node/network-name"
#define ESP_OT_REST_API_NODE_LEADERDATA_PATH "/node/leader-data"
#define ESP_OT_REST_API_NODE_NUMBEROFROUTER_PATH "/node/num-of-router"
#define ESP_OT_REST_API_NODE_EXTPANID_PATH "/node/ext-panid"
#define ESP_OT_REST_API_NODE_BORDERAGENTID_PATH "/node/ba-id"
#define ESP_OT_REST_API_NODE_DATASET_ACTIVE_PATH "/node/dataset/active"
#define ESP_OT_REST_API_NODE_DATASET_PENDING_PATH "/node/dataset/pending"
#define ESP_OT_REST_API_NODE_EPSKC_STATE_PATH "/node/ba-epskc/state"
#define ESP_OT_REST_API_NODE_EPSKC_KEY_PATH "/node/ba-epskc/key"
#define ESP_OT_REST_API_PROPERTIES_PATH "/get_properties"
#define ESP_OT_REST_API_AVAILABLE_NETWORK_PATH "/available_network"
#define ESP_OT_REST_API_NODE_INFORMATION_PATH "/node_information"
#define ESP_OT_REST_API_TOPOLOGY_PATH "/topology"
/* HTTP POST */
#define ESP_OT_REST_API_JOIN_NETWORK_PATH "/join_network"
#define ESP_OT_REST_API_FORM_NETWORK_PATH "/form_network"
#define ESP_OT_REST_API_ADD_NETWORK_PREFIX_PATH "/add_prefix"
#define ESP_OT_REST_API_DELETE_NETWORK_PREFIX_PATH "/delete_prefix"
#define ESP_OT_REST_API_PING_PATH "/ping"
#define ESP_OT_REST_API_IPADDR_PATH "/ipaddr"
#define ESP_OT_REST_API_ADD_IPADDR_PATH "/add_ipaddr"
#define ESP_OT_REST_API_DELETE_IPADDR_PATH "/delete_ipaddr"
/* To implement in the future */
#define ESP_OT_REST_API_COMMISSION_PATH "/commission"
#define ESP_OT_REST_API_NETWORK "/networks"
#define ESP_OT_REST_API_NETWORK_CURRENT "/networks/current"
#define ESP_OT_REST_API_NETWORK_CURRENT_COMMISSION "/networks/commission"
#define ESP_OT_REST_API_NETWORK_CURRENT_PREFIX "/networks/current/prefix"

/*---------------------------------------------------------------------
                            Implement
----------------------------------------------------------------------*/
/**
 * @brief Provides an entry to obtain the Thread device's node information
 *
 * @return The cJSON object of Thread network node information
 */
cJSON *handle_ot_resource_node_information_request(void);

/**
 * @brief Provides an entry to delete the Thread device's node information
 *
 * @return
 *      -   OT_ERROR_NONE   :   On success.
 *      -   Other           :   Fail to delete the node information .
 */
otError handle_ot_resource_node_delete_information_request(void);

/**
 * @brief Collect the Thread network diagnostic TLVs.
 *
 * @return The diagnostic TLV set. The caller frees it with destroy_thread_diagnosticTlv_set().
 */
thread_diagnosticTlv_set_t *handle_ot_resource_network_diagnostics_collect(void);

/**
 * @brief Provide an entry to get current Thread node rloc
 *
 * @return The cJSON object of Thread node rloc
 */
cJSON *handle_ot_resource_node_rloc_request(void);

/**
 * @brief Provide an entry to get current Thread node rloc16
 *
 * @return The cJSON object of Thread node rloc16
 */
cJSON *handle_ot_resource_node_rloc16_request(void);

/**
 * @brief Provide an entry to get current Thread node state
 *
 * @return The cJSON object of Thread node state
 */
cJSON *handle_ot_resource_node_state_request(void);

/**
 * @brief Provide an entry to get current Thread node extended address
 *
 * @return The cJSON object of Thread node extended address
 */
cJSON *handle_ot_resource_node_extaddress_request(void);

/**
 * @brief Provide an entry to get current Thread network name
 *
 * @return The cJSON object of Thread node network name
 */
cJSON *handle_ot_resource_node_network_name_request(void);

/**
 * @brief Provide an entry to get current Thread leader data
 *
 * @return The cJSON object of Thread node leader data
 */
cJSON *handle_ot_resource_node_leader_data_request(void);

/**
 * @brief Provide an entry to get Thread router number
 *
 * @return The cJSON object of Thread  number of router
 */
cJSON *handle_ot_resource_node_numofrouter_request(void);

/**
 * @brief Provide an entry to get Thread extended panid
 *
 * @return The cJSON object of Thread extended panid
 */
cJSON *handle_ot_resource_node_extpanid_request(void);

/**
 * @brief Provide an entry to get Thread border agent id
 *
 * @return The cJSON object of border agent id
 */
cJSON *handle_ot_resource_node_baid_request(void);

/**
 * @brief Handle the Thread dataset get @param request and provide @param log
 *
 * @param [in] request  A cJSON format from http request for getting dataset.
 * @param [out] log     A cJSON String type to record the result of getting dataset.
 *
 * @return              The cJSON object of Thread dataset
 */
cJSON *handle_ot_resource_node_get_dataset_request(const cJSON *request, cJSON *log);

/**
 * @brief Handle the Thread state configuration @param request
 *
 * @param [in] request  A cJSON format from http request for state configuration.
 *
 * @return
 *      -   OT_ERROR_NONE           :   On success.
 *      -   OT_ERROR_INVALID_ARGS   :   The @param request is invalid.
 *      -   OT_ERROR_INVALID_STATE  :   Current device status does not allow state configuration.
 */
otError handle_ot_resource_node_state_put_request(cJSON *request);

/**
 * @brief Handle the Thread dataset set @param request and provide @param log
 *
 * @param [in] request  A cJSON format from http request for setting dataset.
 * @param [out] log     A cJSON String type to record the result of setting dataset.
 *
 */
void handle_ot_resource_node_set_dataset_request(const cJSON *request, cJSON *log);

/**
 * @brief Handle the Thread network formation @param request and provide @param log
 *
 * @param [in] request  A cJSON format from http request for forming network.
 * @param [out] log     A cJSON String type to record the result of network formation.
 *
 * @return
 *      -   OT_ERROR_NONE           :   On success.
 *      -   OT_ERROR_INVALID_ARGS   :   The @param request or @param log is invalid.
 *      -   OT_ERROR_INVALID_STATE  :   The network interface was not not up.
 *      -   OT_ERROR_NO_BUFS        :   Insufficient buffer space to set the Active Operational Dataset.
 *      -   OT_ERROR_NOT_IMPLEMENTED:   The platform does not implement settings functionality.
 *      -   OT_ERROR_FAILED         :   Failed to form network.
 */
otError handle_openthread_form_network_request(const cJSON *request, cJSON *log);

/**
 * @brief Handle the Thread network join @param request and provide @param log
 *
 * @param[in] request   A cJSON format from the request of http.
 * @param[out] log      A cJSON string type to record the result of joining network.
 *
 * @return
 *      -   OT_ERROR_NONE           :   On success.
 *      -   OT_ERROR_INVALID_ARGS   :   The @param request or @param log is invalid.
 *      -   OT_ERROR_INVALID_STATE  :   The network interface was not not up.
 *      -   OT_ERROR_NO_BUFS        :   Insufficient buffer space to set the Active Operational Dataset.
 *      -   OT_ERROR_NOT_IMPLEMENTED:   The platform does not implement settings functionality.
 *      -   OT_ERROR_FAILED         :   Failed to join network.
 */
otError handle_openthread_join_network_request(const cJSON *request, cJSON *log);

/**
 * @brief Add prefix to Thread Network interface.
 *
 * @param[in] request   The prefix cJSON format from http.
 * @return
 *      -   OT_ERROR_NONE           :   On success.
 *      -   OT_ERROR_INVALID_ARGS   :   Invalid @param request.
 *      -   OT_ERROR_NOT_FOUND      :   Could not find the Border Router entry.
 */
otError handle_openthread_add_network_prefix_request(const cJSON *request);

/**
 * @brief Delete prefix from Thread Network interface.
 *
 * @param[in] request   The request from http.
 * @return
 *      -   OT_ERROR_NONE           :   On success.
 *      -   OT_ERROR_INVALID_ARGS   :   Invalid @param request.
 *      -   OT_ERROR_NOT_FOUND      :   Could not find the Border Router entry.
 */
otError handle_openthread_delete_network_prefix_request(const cJSON *request);

/**
 * @brief Commission Thread network by @param request.
 *
 * @param[in] request   The request from http
 * @return
 *      -   OT_ERROR_NONE           :   Successfully started the Commissioner service.
 *      -   OT_ERROR_ALREADY        :   Commissioner is already started.
 *      -   OT_ERROR_INVALID_STATE  :   Device is not currently attached to a network.
 *      -   OT_ERROR_NO_BUFS        :   No buffers available to add the Joiner.
 *      -   OT_ERROR_INVALID_ARGS   :   @p aDiscerner or @p aPskd is invalid.
 *      -   OT_ERROR_INVALID_STATE  :   The commissioner is not active.
 */
otError handle_openthread_network_commission_request(const cJSON *request);

/**
 * @brief Provide an entry to discover Thread available network.
 *
 * @return the cJSON format of the available Thread networks.
 */
cJSON *handle_openthread_available_network_request(void);

/**
 * @brief Provides an entry to obtain and pack the openthread properties.
 *
 * @return The cJSON Object type of Thread network properties.
 */
cJSON *handle_openthread_network_properties_request(void);

/**
 * @brief Handle a ping request to an IPv6 address using the OpenThread ping sender.
 *
 * @param[in] request   A cJSON object containing "address" (IPv6 string), and optionally
 *                      "size" (payload bytes, default 32) and "count" (number of pings, default 4).
 *
 * @return A cJSON object with "replies" array and "statistics" summary, or NULL on failure.
 */
cJSON *handle_openthread_ping_request(const cJSON *request);

/**
 * @brief List all unicast IPv6 addresses on the Thread interface.
 *
 * @return A cJSON array of address objects, or NULL on failure.
 */
cJSON *handle_openthread_ipaddr_list_request(void);

/**
 * @brief Add a unicast IPv6 address to the Thread interface.
 *
 * @param[in] request   A cJSON object containing "address" (IPv6 string).
 * @return A cJSON object with status, or NULL on failure.
 */
cJSON *handle_openthread_add_ipaddr_request(const cJSON *request);

/**
 * @brief Remove a unicast IPv6 address from the Thread interface.
 *
 * @param[in] request   A cJSON object containing "address" (IPv6 string).
 * @return A cJSON object with status, or NULL on failure.
 */
cJSON *handle_openthread_delete_ipaddr_request(const cJSON *request);

/**
 * @brief Get whether the Border Agent ephemeral key (ePSKc) feature is enabled.
 *
 * @return The cJSON string "enabled" or "disabled".
 */
cJSON *handle_ot_resource_node_epskc_state_request(void);

/**
 * @brief Enable or disable the Border Agent ephemeral key (ePSKc) feature.
 *
 * @param[in] request  A cJSON string, either "enable" or "disable".
 *
 * @return
 *      -   OT_ERROR_NONE           :   On success.
 *      -   OT_ERROR_INVALID_ARGS   :   The @param request is invalid.
 */
otError handle_ot_resource_node_epskc_state_put_request(const cJSON *request);

/**
 * @brief Get the status of the Border Agent ephemeral key (ePSKc) session.
 *
 * @return The cJSON object with "state" and "port".
 */
cJSON *handle_ot_resource_node_epskc_key_get_request(void);

/**
 * @brief Generate and activate an ephemeral key (ePSKc).
 *
 * @param[in]  request  An optional cJSON object with "lifetime" (milliseconds) and "port". May be NULL.
 * @param[out] log      A cJSON object used to record the "ErrorCode" (200/400/409/500) of the operation.
 *
 * @return The cJSON object with "tap" and "port" on success, otherwise NULL.
 */
cJSON *handle_ot_resource_node_epskc_key_post_request(const cJSON *request, cJSON *log);

/**
 * @brief Deactivate the currently active ephemeral key (ePSKc), if any.
 */
void handle_ot_resource_node_epskc_key_delete_request(void);

#ifdef __cplusplus
}
#endif
