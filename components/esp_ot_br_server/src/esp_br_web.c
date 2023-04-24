/*
 * SPDX-FileCopyrightText: 2022 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "esp_br_web.h"
#include "cJSON.h"
#include "esp_br_web_library.h"
#include "esp_br_web_package.h"
#include "esp_check.h"
#include "esp_err.h"
#include "esp_event.h"
#include "esp_http_server.h"
#include "esp_log.h"
#include "esp_openthread.h"
#include "esp_spiffs.h"
#include "esp_vfs.h"
#include "http_parser.h"
#include "protocol_examples_common.h"
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "openthread/error.h"

#define MAX_FILE_SIZE (200 * 1024) // 200 KB
#define MAX_FILE_SIZE_STR "200KB"
#define SCRATCH_BUFSIZE 1024 /* Scratch buffer size */
#define VFS_PATH_MAXNUM 15
#define SERVER_IPV4_LEN 16
#define FILE_CHUNK_SIZE 1024
#define MAX_URI_NUMS 10
#define WEB_TAG "obtr_web"

/**
 * @brief The basic information for http_server
 */
typedef struct http_server {
    httpd_handle_t handle;    /* server handle, unique */
    char ip[SERVER_IPV4_LEN]; /* ip */
    uint16_t port;            /* port */
} http_server_t;

/**
 * @brief The basic configuration for http_server
 */
typedef struct http_server_data {
    char base_path[ESP_VFS_PATH_MAX + 1]; /* the storaged file path */
    char scratch[SCRATCH_BUFSIZE];        /* scratch buffer for temporary storage during file transfer */
} http_server_data_t;

static http_server_t g_server = {NULL, "", 80}; /* the instance of server */

/**
 * @brief The basic parameter definition for parsing url
 */
#define PROTLOCOL_MAX_SIZE 12
#define FILENAME_MAX_SIZE 64
#define FILEPATH_MAX_SIZE (FILENAME_MAX_SIZE + ESP_VFS_PATH_MAX)
typedef struct request_url {
    char protocol[PROTLOCOL_MAX_SIZE];
    uint16_t port;
    char file_name[FILENAME_MAX_SIZE];
    char file_path[FILEPATH_MAX_SIZE];
} reqeust_url_t;

/*-----------------------------------------------------
 Note：REST API Configure
-----------------------------------------------------*/
/**
 * @brief The function is to convert client's http request message to cSJON type.
 *
 * @param[in] req is the http request from web client.
 * @return the json type for http request.
 * @note returned result MUST be released.
 */
static cJSON *http_request_convert2_json(httpd_req_t *req)
{
    int total_len = req->content_len;
    int cur_len = 0;
    char *buf = ((http_server_data_t *)(req->user_ctx))->scratch;
    int received = 0;
    if (total_len >= SCRATCH_BUFSIZE) /* Respond with 500 Internal Server Error */
    {
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "The content of packet is too long");
        return NULL;
    }
    while (cur_len < total_len) {
        received = httpd_req_recv(req, buf + cur_len, total_len);
        if (received <= 0) /* Respond with 500 Internal Server Error */
        {
            httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Internal Server Error[500]");
            return NULL;
        }
        cur_len += received;
    }
    buf[total_len] = '\0';
    cJSON *root = cJSON_Parse(buf);

    return root;
}

/*-----------------------------------------------------
 Note：Openthread Discover
-----------------------------------------------------*/
/**
 * @brief The function is to handle a client's request which requires to get the available thread networks by 'HTTP_GET'
 * way.
 *
 * @param[in] req is http request from web client.
 * @return
 *      -   ESP_OK   : On success
 *      -   ESP_ERR_INVALID_ARG : Null arguments
 *      -   ESP_ERR_HTTPD_INVALID_REQ : Invalid request pointer
 *      -   ESP_FAIL: On failure
 */
static esp_err_t thread_networks_scan_get_handler(httpd_req_t *req)
{
    ESP_LOGI(WEB_TAG, "<==================== Thread Discover ======================>");
    ESP_LOGI(WEB_TAG, "Start to scan Thread networks");
    ESP_LOGI(WEB_TAG, "<==========================================================>");
    esp_err_t ret = ESP_OK;
    char *msg = NULL;
    cJSON *response = scan_available_openthread_networks();
    ESP_GOTO_ON_FALSE(response, ESP_FAIL, exit, WEB_TAG, "Failed to SCAN Thread available networks");
    msg = cJSON_Print(response);
    ESP_LOGD(WEB_TAG, "send: %s\r\n", msg);

    ESP_GOTO_ON_ERROR(httpd_resp_set_type(req, "application/json"), exit, WEB_TAG, "Failed to set http type");
    ESP_GOTO_ON_ERROR(httpd_resp_sendstr(req, msg), exit, WEB_TAG, "Failed to send http respond");

exit:
    cJSON_free((void *)msg);
    cJSON_Delete(response);
    return ret;
}

/*-----------------------------------------------------
 Note：Openthread Join
-----------------------------------------------------*/
/**
 * @brief The function is to handle a request from client, which requires Thread to join a network.
 *
 * @param[in] req is the request for http_client.
 * @return
 *      -   ESP_OK: ESP_OK: on success
 *      -   ESP_FAIL: on failure.
 */
static esp_err_t thread_network_join_post_handler(httpd_req_t *req)
{
    esp_err_t ret = ESP_OK;
    cJSON *response = NULL;
    char *msg = NULL;
    thread_network_join_param_t param;

    cJSON *root = http_request_convert2_json(req);
    ESP_GOTO_ON_FALSE(root, ESP_FAIL, exit, WEB_TAG, "Failed to parse the JOIN package");

    network_join_param_init(&param);
    ESP_GOTO_ON_FALSE(!join_param_json_convert2_struct(root, &param), ESP_FAIL, exit, WEB_TAG,
                      "Failed to convert JOIN json");
    ESP_GOTO_ON_FALSE((response = join_openthread_network(&param)), ESP_FAIL, exit, WEB_TAG,
                      "Failed to JOIN openthread network");
    msg = cJSON_Print(response);
    ESP_GOTO_ON_ERROR(httpd_resp_sendstr(req, msg), exit, WEB_TAG, "Failed to send http respond");
exit:
    cJSON_Delete(response);
    cJSON_Delete(root);
    free_network_join_param(&param);
    return ret;
}

/*-----------------------------------------------------
 Note：Openthread Form
-----------------------------------------------------*/
/**
 * @brief The function is to handle a request from client, which requires Thread to form a Network.
 *
 * @param[in] req is the request from http_client.
 * @return
 *      -   ESP_OK : On success
 *      -   ESP_ERR_INVALID_ARG : Null request pointer
 *      -   ESP_ERR_HTTPD_RESP_HDR    : Essential headers are too large for internal buffer
 *      -   ESP_ERR_HTTPD_RESP_SEND   : Error in raw send
 *      -   ESP_ERR_HTTPD_INVALID_REQ : Invalid request
 */
static esp_err_t thread_network_form_post_handler(httpd_req_t *req)
{
    esp_err_t ret = ESP_OK;
    cJSON *response = NULL;
    char *msg = NULL;
    thread_network_form_param_t param;
    cJSON *root = http_request_convert2_json(req);
    ESP_GOTO_ON_FALSE(root, ESP_FAIL, exit, WEB_TAG, "Failed to parse the FORM package");

    network_form_param_init(&param);
    ESP_GOTO_ON_FALSE(!form_param_json_convert2_struct(root, &param), OT_ERROR_INVALID_ARGS, exit, WEB_TAG,
                      "Failed to parse form network");
    ESP_GOTO_ON_FALSE((response = form_openthread_network(&param)), ESP_FAIL, exit, WEB_TAG,
                      "Failed to form Thread network");
    msg = cJSON_Print(response);
    ESP_GOTO_ON_FALSE(!httpd_resp_sendstr(req, msg), ESP_FAIL, exit, WEB_TAG, "Failed to send httpd respons");

exit:
    cJSON_free(root);
    cJSON_free((void *)msg);
    cJSON_Delete(response);
    free_network_form_param(&param);
    return ret;
}

static esp_err_t thread_network_add_prefix_post_handler(httpd_req_t *req)
{
    esp_err_t ret = ESP_OK;
    cJSON *response = NULL;
    char *msg = NULL;
    cJSON *root = http_request_convert2_json(req);
    ESP_GOTO_ON_FALSE(root, ESP_FAIL, exit, WEB_TAG, "Failed to parse the add prefix package");
    ESP_GOTO_ON_FALSE((response = add_openthread_network_prefix(root)), ESP_FAIL, exit, WEB_TAG,
                      "Failed to ADD Thread network prefix");
    msg = cJSON_Print(response);
    ESP_GOTO_ON_FALSE(!httpd_resp_sendstr(req, msg), ESP_FAIL, exit, WEB_TAG, "Failed to send httpd respons");
exit:
    cJSON_free(root);
    cJSON_free((void *)msg);
    cJSON_Delete(response);
    return ret;
}
static esp_err_t thread_network_delete_prefix_post_handler(httpd_req_t *req)
{
    esp_err_t ret = ESP_OK;
    cJSON *response = NULL;
    char *msg = NULL;
    cJSON *root = http_request_convert2_json(req);
    ESP_GOTO_ON_FALSE(root, ESP_FAIL, exit, WEB_TAG, "Failed to parse the delete prefix package");
    ESP_GOTO_ON_FALSE((response = delete_openthread_network_prefix(root)), ESP_FAIL, exit, WEB_TAG,
                      "Failed to DELETE Thread network prefix");
    msg = cJSON_Print(response);
    ESP_GOTO_ON_FALSE(!httpd_resp_sendstr(req, msg), ESP_FAIL, exit, WEB_TAG, "Failed to send httpd respons");
exit:
    cJSON_free(root);
    cJSON_free((void *)msg);
    cJSON_Delete(response);
    return ret;
}
static esp_err_t thread_network_commission_post_handler(httpd_req_t *req)
{
    esp_err_t ret = ESP_OK;
    cJSON *response = NULL;
    char *msg = NULL;
    cJSON *root = http_request_convert2_json(req);
    ESP_GOTO_ON_FALSE(root, ESP_FAIL, exit, WEB_TAG, "Failed to parse the add prefix package");

    ESP_GOTO_ON_FALSE((response = openthread_network_commissioner(root)), ESP_FAIL, exit, WEB_TAG,
                      "Failed to start Thread network COMMISSIONER");
    msg = cJSON_Print(response);
    ESP_GOTO_ON_FALSE(!httpd_resp_sendstr(req, msg), ESP_FAIL, exit, WEB_TAG, "Failed to send httpd respons");
exit:
    cJSON_free(root);
    cJSON_free((void *)msg);
    cJSON_Delete(response);
    return ret;
}
static esp_err_t thread_network_topology_get_handler(httpd_req_t *req)
{
    // ESP_RETURN_ON_FALSE(req, ESP_FAIL, WEB_TAG, "Failed to parse the diagnostics of http request");
    ESP_LOGI(WEB_TAG, "<==================== Thread Topology =======================>");
    ESP_LOGI(WEB_TAG, "Thread diagnostic Tlv Start.");
    ESP_LOGI(WEB_TAG, "<============================================================>");
    esp_err_t ret = ESP_OK;
    char *msg = NULL;
    cJSON *root = NULL;
    cJSON *error = NULL;
    cJSON *message = NULL;
    cJSON *result = get_thread_network_tolplogy();
    ESP_LOGW(WEB_TAG, "get_thread_network_tolplogy\r\n");
    ESP_GOTO_ON_FALSE(result, ESP_FAIL, exit, WEB_TAG, "Failed to get Thread Network Topology");
    error = !result ? cJSON_CreateNumber((uint32_t)OT_ERROR_NONE) : cJSON_CreateNumber((uint32_t)OT_ERROR_FAILED);
    message = !result ? cJSON_CreateString("Topology: Failure") : cJSON_CreateString("Topology: Success");
    ESP_LOGW(WEB_TAG, "result\n");
    root = respond_package(error, result, message);
    msg = cJSON_Print(root);
    ESP_LOGD(WEB_TAG, "send: %s\r\n", msg);
    ESP_LOGW(WEB_TAG, "topology\r\n");
    ESP_GOTO_ON_ERROR(httpd_resp_set_type(req, "application/json"), exit, WEB_TAG, "Failed to set http type");
    ESP_GOTO_ON_ERROR(httpd_resp_sendstr(req, msg), exit, WEB_TAG, "Failed to send http respond");

exit:
    cJSON_free((void *)msg);
    cJSON_Delete(root);
    return ret;
}

static esp_err_t thread_network_current_node_get_handler(httpd_req_t *req)
{
    // ESP_RETURN_ON_FALSE(req, ESP_FAIL, WEB_TAG, "Failed to parse the node information of http request");
    ESP_LOGI(WEB_TAG, "<==================== Information ======================>");
    ESP_LOGI(WEB_TAG, "Extract Thread Node Information");
    ESP_LOGI(WEB_TAG, "<=======================================================>");
    esp_err_t ret = ESP_OK;
    char *msg = NULL;
    cJSON *root = NULL;
    cJSON *error = NULL;
    cJSON *message = NULL;
    cJSON *result = get_current_thread_node_information();
    ESP_GOTO_ON_FALSE(result, ESP_FAIL, exit, WEB_TAG, "Failed to get current thread node information");
    error = !result ? cJSON_CreateNumber((uint32_t)OT_ERROR_NONE) : cJSON_CreateNumber((uint32_t)OT_ERROR_FAILED);
    message = !result ? cJSON_CreateString("Get Node: Failure") : cJSON_CreateString("Get Node: Success");
    root = respond_package(error, result, message);

    msg = cJSON_Print(root);
    ESP_LOGW(WEB_TAG, "send: %s\r\n", msg);
    ESP_GOTO_ON_ERROR(httpd_resp_set_type(req, "application/json"), exit, WEB_TAG, "Failed to set http type");
    ESP_GOTO_ON_ERROR(httpd_resp_sendstr(req, msg), exit, WEB_TAG, "Failed to send http respond");

exit:
    cJSON_free((void *)msg);
    cJSON_Delete(root);
    return ret;
}
/*-----------------------------------------------------
 Note：Openthread Status
-----------------------------------------------------*/
/**
 * @brief The function is to response the requirement from client by "HTTP_GET" which need to get thread status.
 *
 * @param[in] req is the request from http_client.
 * @return
 *      -   ESP_OK : On success
 *      -   ESP_ERR_INVALID_ARG : Null request pointer
 *      -   ESP_ERR_HTTPD_RESP_HDR    : Essential headers are too large for internal buffer
 *      -   ESP_ERR_HTTPD_RESP_SEND   : Error in raw send
 *      -   ESP_ERR_HTTPD_INVALID_REQ : Invalid request
 */
static esp_err_t thread_network_status_get_handler(httpd_req_t *req)
{
    esp_err_t ret = ESP_OK;
    char *msg = NULL;
    cJSON *response = obtain_thread_network_information(); /* encode json package */
    ESP_GOTO_ON_FALSE(!httpd_resp_set_type(req, "application/json"), ESP_FAIL, exit, WEB_TAG,
                      "Failed to send httpd application/json type");
    msg = cJSON_Print(response);
    ESP_GOTO_ON_FALSE(!httpd_resp_sendstr(req, msg), ESP_FAIL, exit, WEB_TAG, "Failed to send httpd respond");

exit:
    free((void *)msg);
    cJSON_Delete(response);

    return ret;
}

/*-----------------------------------------------------
 Note：Handling for Client request
-----------------------------------------------------*/
/**
 * @brief The function is to return a blank html to client. when client accesses a error link, the function will be
 * call.
 *
 * @param[in] req is request from client's browser
 * @return
 *      -   ESP_OK : On success
 *      -   ESP_ERR_INVALID_ARG : Null request pointer
 *      -   ESP_ERR_HTTPD_RESP_HDR    : Essential headers are too large for internal buffer
 *      -   ESP_ERR_HTTPD_RESP_SEND   : Error in raw send
 *      -   ESP_ERR_HTTPD_INVALID_REQ : Invalid request
 */
static esp_err_t blank_html_get_handler(httpd_req_t *req)
{
    ESP_RETURN_ON_ERROR(httpd_resp_set_status(req, "307 Temporary Redirect"), WEB_TAG,
                        "Failed to set http respond status");
    ESP_RETURN_ON_ERROR(httpd_resp_set_hdr(req, "Location", "/"), WEB_TAG, "Failed to set http respond hdr");
    ESP_RETURN_ON_ERROR(httpd_resp_send(req, NULL, 0), WEB_TAG, "Failed to send http respond");
    return ESP_OK;
}

/**
 * @brief The function is to provide the favicon for GUI.
 *
 * @param[in] req is the request from client's browser.
 * @return
 *      -   ESP_OK : On success
 *      -   ESP_ERR_INVALID_ARG : Null request pointer
 *      -   ESP_ERR_HTTPD_RESP_HDR    : Essential headers are too large for internal buffer
 *      -   ESP_ERR_HTTPD_RESP_SEND   : Error in raw send
 *      -   ESP_ERR_HTTPD_INVALID_REQ : Invalid request
 */
static esp_err_t favicon_get_handler(httpd_req_t *req)
{
    extern const unsigned char favicon_ico_start[] asm("_binary_favicon_ico_start");
    extern const unsigned char favicon_ico_end[] asm("_binary_favicon_ico_end");
    const size_t favicon_ico_size = (favicon_ico_end - favicon_ico_start);

    ESP_RETURN_ON_ERROR(httpd_resp_set_type(req, "image/x-icon"), WEB_TAG, "Failed to set http respond type");
    ESP_RETURN_ON_ERROR(httpd_resp_send(req, (const char *)favicon_ico_start, favicon_ico_size), WEB_TAG,
                        "Failed to send http respond");
    return ESP_OK;
}

/**
 * @brief The function provide a method to send message to @param req client accord to @param path.
 *
 * @param[in] req  is the request from the client
 * @param[in] path represents the path of file which will be sent.
 * @return
 *      -   ESP_OK: on success
 *      -   ESP_FAIL: on failure
 */
static esp_err_t httpd_resp_send_spiffs_file(httpd_req_t *req, char *path)
{
    ESP_LOGI(WEB_TAG, "-------------------------------------------");
    ESP_LOGI(WEB_TAG, "Reading %s", path);

    FILE *fp = fopen(path, "r"); // Open and read file

    ESP_RETURN_ON_FALSE(fp, ESP_FAIL, WEB_TAG, "Failed to open %s file", path);

    char buf[FILE_CHUNK_SIZE]; // the size of chunk
    while (!feof(fp) && !ferror(fp)) {
        fread(buf, FILE_CHUNK_SIZE - 1, 1, fp);
        buf[FILE_CHUNK_SIZE - 1] = '\0';
        httpd_resp_sendstr_chunk(req, buf);
        memset(buf, 0, sizeof(buf));
    };
    return fclose(fp) == 0 ? ESP_OK : ESP_FAIL;
}

/**
 * @brief The function is to provide the index.html for GUI,when the client login the web.
 *
 * @param[in] req is the request from client's browser.
 * @param[in] path points to the index.hrml path.
 * @return
 *      -   ESP_OK : On success
 *      -   ESP_ERR_INVALID_ARG : Null request pointer
 *      -   ESP_ERR_HTTPD_RESP_HDR    : Essential headers are too large for internal buffer
 *      -   ESP_ERR_HTTPD_RESP_SEND   : Error in raw send
 *      -   ESP_ERR_HTTPD_INVALID_REQ : Invalid request
 */
static esp_err_t index_html_get_handler(httpd_req_t *req, char *path)
{
    ESP_RETURN_ON_ERROR(httpd_resp_send_spiffs_file(req, path), WEB_TAG, "Failed to send index html file");
    ESP_RETURN_ON_ERROR(httpd_resp_sendstr_chunk(req, NULL), WEB_TAG, "Failed to send http string chunk");
    return ESP_OK;
}

static esp_err_t style_css_get_handler(httpd_req_t *req, char *path)
{
    // send content-type："text/css" in http-header
    ESP_RETURN_ON_ERROR(httpd_resp_set_type(req, "text/css"), WEB_TAG, "Failed to set http text/css type");
    ESP_RETURN_ON_ERROR(httpd_resp_send_spiffs_file(req, path), WEB_TAG, "Failed to send css file");
    ESP_RETURN_ON_ERROR(httpd_resp_sendstr_chunk(req, NULL), WEB_TAG, "Failed to send http string chunk");
    return ESP_OK;
}

static esp_err_t script_js_get_handler(httpd_req_t *req, char *path)
{
    // send content-type："application/javascript" in http-header
    ESP_RETURN_ON_ERROR(httpd_resp_set_type(req, "application/javascript"), WEB_TAG,
                        "Failed to set http application/javascript type");
    ESP_RETURN_ON_ERROR(httpd_resp_send_spiffs_file(req, path), WEB_TAG, "Failed to send js file");
    ESP_RETURN_ON_ERROR(httpd_resp_sendstr_chunk(req, NULL), WEB_TAG, "Failed to send http string chunk");
    return ESP_OK;
}

/**
 * @brief The function is to parse @param parse_url to obtain valid information for returning
 *
 * @param[in] uri       is a pointer points the request uri from client
 * @param[in] parse_url is a pointer points to the result structure for @function "http_parser_parse_url()".
 * @param[in] base_path is a pointer points the base files path.
 * @return the valid information from @param parse_url
 */
static reqeust_url_t parse_request_url_information(const char *uri, const struct http_parser_url *parse_url,
                                                   const char *base_path)
{
    reqeust_url_t ret = {
        .protocol = "http",
        .port = 80,
        .file_name = "",
        .file_path = "",
    };
    ret.port = parse_url->port;
    if ((parse_url->field_set & (1 << UF_SCHEMA)) != 0 && PROTLOCOL_MAX_SIZE > parse_url->field_data[UF_SCHEMA].len) {
        memcpy(ret.protocol, uri + parse_url->field_data[UF_SCHEMA].off, parse_url->field_data[UF_SCHEMA].len);
        ret.protocol[parse_url->field_data[UF_SCHEMA].len] = '\0';
    }

    if ((parse_url->field_set & (1 << UF_PATH)) != 0 && FILENAME_MAX_SIZE > parse_url->field_data[UF_PATH].len) {
        memcpy(ret.file_name, uri + parse_url->field_data[UF_PATH].off, parse_url->field_data[UF_PATH].len);
        ret.file_name[parse_url->field_data[UF_PATH].len] = '\0';
        memcpy(ret.file_path, base_path, strlen(base_path));
        strcat(ret.file_path, ret.file_name);
    }
    return ret;
}

/**
 * @brief The function is to verify and handle the client's default request, return corrresponding file to client.
 *
 * @param[in] req is a request of http client.
 * @return
 *      -   ESP_OK: on success
 *      -   ESP_FAIL: on failure.
 */
static esp_err_t default_urls_get_handler(httpd_req_t *req)
{
    struct http_parser_url url;
    ESP_RETURN_ON_ERROR(http_parser_parse_url(req->uri, strlen(req->uri), 0, &url), WEB_TAG, "Failed to parse url");
    reqeust_url_t info =
        parse_request_url_information(req->uri, &url, ((http_server_data_t *)req->user_ctx)->base_path);

    ESP_LOGI(WEB_TAG, "-------------------------------------------");
    ESP_LOGI(WEB_TAG, "%s", info.file_name);
    if (!strcmp(info.file_name, "")) // check the filename.
    {
        ESP_LOGE(WEB_TAG, "Filename is too long or url error"); /* Respond with 500 Internal Server Error */
        ESP_RETURN_ON_ERROR(
            httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Filename is too long or url error"), WEB_TAG,
            "Failed to send error code");
        return ESP_FAIL;
    }
    if (strcmp(info.file_name, "/") == 0) {
        return blank_html_get_handler(req);
    } else if (strcmp(info.file_name, "/index.html") == 0) {
        return index_html_get_handler(req, info.file_path);
    } else if (strcmp(info.file_name, "/static/style.css") == 0) {
        return style_css_get_handler(req, info.file_path);
    } else if (strcmp(info.file_name, "/static/restful.js") == 0) {
        return script_js_get_handler(req, info.file_path);
    } else if (strcmp(info.file_name, "/static/bootstrap.min.css") == 0) {
        return script_js_get_handler(req, info.file_path);
    } else if (strcmp(info.file_name, "/favicon.ico") == 0) {
        return favicon_get_handler(req);
    } else {
        ESP_RETURN_ON_ERROR(httpd_resp_send_err(req, HTTPD_404_NOT_FOUND, "File does not exist"), WEB_TAG,
                            "Failed to send error code");
        ESP_LOGE(WEB_TAG, "Failed to stat file : %s", info.file_path); /* Respond with 404 Not Found */
        return ESP_FAIL;
    }
    return ESP_OK;
}

/*-----------------------------------------------------
 Note：Server Start
-----------------------------------------------------*/
/**
 * @brief The function is to create an HTTP server and register an accessible URI
 *
 * @param[in] base_path is a string represents the basic path of http_server files.
 * @param[in] host_ip   is a IPvr4 address provided by the connected wifi, recorded by g_server.ip
 * @return
 *      -   ESP_OK: on success
 *      -   ESP_FAIL: on failure
 */
static esp_err_t start_esp_br_http_server(const char *base_path, const char *host_ip)
{
    static http_server_data_t *server_data = NULL;
    ESP_RETURN_ON_FALSE(base_path, ESP_FAIL, WEB_TAG, "Invalid http server path");
    strcpy(g_server.ip, host_ip);

    // avoid to create server twice
    ESP_RETURN_ON_FALSE(!server_data, ESP_ERR_INVALID_STATE, WEB_TAG, "Http server has already been created");
    // malloc the buffer of server, when stop server, the memory needs to free
    server_data = calloc(1, sizeof(http_server_data_t));
    ESP_RETURN_ON_FALSE(server_data, ESP_ERR_NO_MEM, WEB_TAG, "Failed to allocate memory for server");
    // take the path of web_server in flash as the root directory of the server
    strlcpy(server_data->base_path, base_path, sizeof(server_data->base_path));

    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.max_uri_handlers = MAX_URI_NUMS;
    config.max_resp_headers = MAX_URI_NUMS;
    // Use the URI wildcard matching function to allow the same handler to respond to multiple different target URIs
    // that match the wildcard scheme
    config.uri_match_fn = httpd_uri_match_wildcard;
    config.stack_size = 10 * 1024;
    g_server.port = config.server_port;

    // start http_server
    ESP_RETURN_ON_FALSE(!httpd_start(&g_server.handle, &config), ESP_FAIL, WEB_TAG, "Failed to start web server");

    httpd_uri_t default_uris_get = {.uri = "/*", // Match all URIs of type /path/to/file
                                    .method = HTTP_GET,
                                    .handler = default_urls_get_handler,
                                    .user_ctx = server_data};
    httpd_uri_t thread_network_status_uris_get = {.uri = "/get_properties", // Thread STATUS API
                                                  .method = HTTP_GET,
                                                  .handler = thread_network_status_get_handler,
                                                  .user_ctx = server_data};
    httpd_uri_t thread_network_scan_uris_get = {.uri = "/available_network", // Thread SCAN API
                                                .method = HTTP_GET,
                                                .handler = thread_networks_scan_get_handler,
                                                .user_ctx = server_data};
    httpd_uri_t thread_network_join_uris_post = {.uri = "/join_network", // Thread JOIN API
                                                 .method = HTTP_POST,
                                                 .handler = thread_network_join_post_handler,
                                                 .user_ctx = server_data};
    httpd_uri_t thread_network_form_uris_post = {.uri = "/form_network", // Thread FORM API
                                                 .method = HTTP_POST,
                                                 .handler = thread_network_form_post_handler,
                                                 .user_ctx = server_data};
    httpd_uri_t thread_network_add_prefix_uris_post = {.uri = "/add_prefix", // Thread ADD PREFIX API
                                                       .method = HTTP_POST,
                                                       .handler = thread_network_add_prefix_post_handler,
                                                       .user_ctx = server_data};
    httpd_uri_t thread_network_delete_prefix_uris_post = {.uri = "/delete_prefix", // Thread DELETE PREFIX API
                                                          .method = HTTP_POST,
                                                          .handler = thread_network_delete_prefix_post_handler,
                                                          .user_ctx = server_data};
    httpd_uri_t thread_network_commission_uris_post = {.uri = "/commission", // Thread COMMISSION API
                                                       .method = HTTP_POST,
                                                       .handler = thread_network_commission_post_handler,
                                                       .user_ctx = server_data};
    httpd_uri_t thread_network_topology_uris_post = {.uri = "/diagnostics", // Thread TOPOLOGY API
                                                     .method = HTTP_GET,
                                                     .handler = thread_network_topology_get_handler,
                                                     .user_ctx = server_data};
    httpd_uri_t thread_network_node_info_uris_post = {.uri = "/node", // Thread TOPOLOGY API
                                                      .method = HTTP_GET,
                                                      .handler = thread_network_current_node_get_handler,
                                                      .user_ctx = server_data};

    httpd_register_uri_handler(g_server.handle, &thread_network_status_uris_get);
    httpd_register_uri_handler(g_server.handle, &thread_network_scan_uris_get);
    httpd_register_uri_handler(g_server.handle, &thread_network_join_uris_post);
    httpd_register_uri_handler(g_server.handle, &thread_network_form_uris_post);
    httpd_register_uri_handler(g_server.handle, &thread_network_add_prefix_uris_post);
    httpd_register_uri_handler(g_server.handle, &thread_network_delete_prefix_uris_post);
    httpd_register_uri_handler(g_server.handle, &thread_network_commission_uris_post);
    httpd_register_uri_handler(g_server.handle, &thread_network_topology_uris_post);
    httpd_register_uri_handler(g_server.handle, &thread_network_node_info_uris_post);
    httpd_register_uri_handler(g_server.handle, &default_uris_get);

    // Show the login address in the console
    ESP_LOGI(WEB_TAG, "%s\r\n", "<=======================server start========================>");
    ESP_LOGI(WEB_TAG, "http://%s:%d/index.html\r\n", g_server.ip, g_server.port);
    ESP_LOGI(WEB_TAG, "%s\r\n", "<===========================================================>");

    // thread_network_current_node_get_handler(NULL);
    // thread_network_topology_get_handler(NULL);
    return ESP_OK;
}

void connect_handler(void *arg, esp_event_base_t event_base, int32_t event_id, void *event_data, const char *base_path)
{
    httpd_handle_t *server = (httpd_handle_t *)arg;
    ESP_RETURN_ON_FALSE(server, , WEB_TAG, "Http server is invalid, failed to start it");
    ESP_LOGI(WEB_TAG, "Start the web server for Openthread Border Router");
    *server = (httpd_handle_t *)start_esp_br_http_server(base_path, g_server.ip);
}

/*-----------------------------------------------------
 Note：Server Stop
-----------------------------------------------------*/
void stop_httpserver(httpd_handle_t server)
{
    httpd_stop(server); // Stop the httpd server
}

void disconnect_handler(void *arg, esp_event_base_t event_base, int32_t event_id, void *event_data)
{
    http_server_data_t *data = (http_server_data_t *)event_data;
    if (data) {
        free(data);
        data = NULL;
    }
    httpd_handle_t *server = (httpd_handle_t *)arg;
    ESP_RETURN_ON_FALSE(server, , WEB_TAG, "Web server is valid, failed to stop it");
    ESP_LOGI(WEB_TAG, "Stop the web server for Openthread Border Router");
    stop_httpserver(*server);
    *server = NULL;
}

/*-----------------------------------------------------
 Note：FreeRTOS task
-----------------------------------------------------*/
static void ot_task_br_web(void *arg)
{
    esp_netif_t *netif = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
    esp_netif_ip_info_t ip_info;
    char ipv4_address[SERVER_IPV4_LEN];
    esp_netif_get_ip_info(netif, &ip_info);
    sprintf((char *)ipv4_address, IPSTR, IP2STR(&ip_info.ip));
    start_esp_br_http_server((const char *)arg, (char *)ipv4_address);
    vTaskDelete(NULL);
}

void esp_br_web_start(char *base_path)
{
    xTaskCreate(ot_task_br_web, "ot_task_br_web", 4096 * 2, base_path, 4, NULL);
}
