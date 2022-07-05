#include "ot_server.h"
#include "ot_server_package.h"

#include <stdio.h>
#include <string.h>
#include <sys/unistd.h>
#include <sys/stat.h>
#include <sys/param.h>
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_spiffs.h"
#include "esp_netif.h"
#include "esp_err.h"
#include "esp_vfs_fat.h"
#include "nvs_flash.h"
#include "sdkconfig.h"
#include "driver/sdspi_host.h"
#include "driver/spi_common.h"
#include "sdmmc_cmd.h"
#include "soc/soc_caps.h"
#include "driver/sdmmc_host.h"
#include "cJSON.h"
#include "esp_vfs.h"
#include "esp_spiffs.h"
#include "esp_http_server.h"
#include "protocol_examples_common.h"




#define MAX_FILE_SIZE       (200*1024)          // 200 KB
#define MAX_FILE_SIZE_STR   "200KB"
#define SCRATCH_BUFSIZE     8192               /* Scratch buffer size */
#define VFS_PATH_MAXNUM     15
#define MAX_WS_QUEUE_SIZE   5
#define SERVER_IPV4_LEN     16
#define FILE_CHUNK_SIZE     1024
#define HTTP_SERVER_TAG     "http_Server"
#define SPIFFS_TAG          "spiffs"
#define PRINT_LOG           1 
/**
 * @brief some information for http_server 
 */
typedef struct http_server
{
    httpd_handle_t handle;                          /* Server handle, unique */
    char ip[SERVER_IPV4_LEN];                       /* ip */
    uint16_t port;                                  /* port */
}http_server_t;
static http_server_t g_server={NULL,"",80};         /* the instance of server */
/**
 * @brief some configure for http_server 
 */
typedef struct http_server_data {
    char base_path[ESP_VFS_PATH_MAX+1];    /* Base path of file storage */
    char scratch[SCRATCH_BUFSIZE];         /* Scratch buffer for temporary storage during file transfer */
}http_server_data_t;

/*-----------------------------------------------------
 Note：Handling for Client request
-----------------------------------------------------*/
/**
 * @brief provide the blank page of html
 * @param req the request from client's browser
 * @return ESP_OK: response is completed
 */
static esp_err_t blank_html_get_handler(httpd_req_t *req)
{
    httpd_resp_set_status(req, "307 Temporary Redirect");
    httpd_resp_set_hdr(req, "Location", "/");
    return httpd_resp_send(req, NULL, 0);       /* Response body can be empty */
}
/**
 * @brief provide the favicon for GUI
 * @param req the request from client's browser
 * @return ESP_OK: response is completed
 */
static esp_err_t favicon_get_handler(httpd_req_t *req)
{
    extern const unsigned char favicon_ico_start[] asm("_binary_favicon_ico_start");
    extern const unsigned char favicon_ico_end[]   asm("_binary_favicon_ico_end");
    const size_t favicon_ico_size = (favicon_ico_end - favicon_ico_start);
    httpd_resp_set_type(req, "image/x-icon");                   /* notice resp type to browser*/
    httpd_resp_send(req, (const char *)favicon_ico_start, favicon_ico_size);
    return ESP_OK;
}


/**
 * @brief get a chuck of file and copy to buf
 * @param fp a file pointer
 * @param buf the contianer for saving the file data
 * @param sz the max size of chunk
 * @return ssize_t: if return 'EOF' ,the file geting complete, else the chunk is full.
 */
static ssize_t get_file_chunk(FILE *fp, char *buf , uint32_t sz)
{      
    ssize_t byte = 0;
    uint32_t cnt = 0;
    while(cnt < sz -1 && (byte =fgetc(fp)) != EOF )    
        buf[cnt++] = byte;

    buf[cnt]= '\0';

    if(byte == EOF  && cnt == 0)
        return EOF;
        
    return cnt;
}

/**
 * @brief send msg to client accord to the path of file 
 * @param req the request from the client
 * @param path the path of file
 * @return Whether the message is sent or not
 */
static esp_err_t httpd_resp_send_spiffs_file(httpd_req_t *req, char *path)
{
    ESP_LOGI(SPIFFS_TAG, "Reading %s",path);

    FILE* fp = fopen(path, "r");            // Open for reading file
    if (fp == NULL) {
        ESP_LOGE(SPIFFS_TAG, "Failed to open file");
        return ESP_FAIL;
    }
    char buf[FILE_CHUNK_SIZE];             //the size of chunk
    ssize_t len = 0;
    // while((len = get_file_chunk(fp,buf,sizeof(buf)) != EOF))
    // {
    //     httpd_resp_sendstr_chunk(req, buf);
    //     memset(buf,0,sizeof(buf));
    // }
    while(!feof(fp) && !ferror(fp))
    {
        fread(buf,FILE_CHUNK_SIZE,1,fp);
        httpd_resp_sendstr_chunk(req, buf);
        memset(buf,0,sizeof(buf));
    }
    fclose(fp);
    return ESP_OK;
}

/**
 * @brief provide the index.html for GUI
 * @param req the request from client's browser
 * @return ESP_OK: response is completed
 */
static esp_err_t index_html_get_handler(httpd_req_t *req,char *path)
{

    esp_err_t ret = httpd_resp_send_spiffs_file(req,path);
    httpd_resp_sendstr_chunk(req, NULL);   //end

    return ret;
}

static esp_err_t style_css_get_handler(httpd_req_t *req,char *path)
{
    httpd_resp_set_type(req, "text/css");                   //send content-type："text/css" in http-header
    esp_err_t ret = httpd_resp_send_spiffs_file(req,path);
    httpd_resp_sendstr_chunk(req, NULL); 
    return ret;
}
static esp_err_t script_js_get_handler(httpd_req_t *req,char *path)
{
    httpd_resp_set_type(req, "application/javascript");     //send content-type："application/javascript" in http-header
    esp_err_t ret = httpd_resp_send_spiffs_file(req,path);
    httpd_resp_sendstr_chunk(req, NULL); 
    return ret;
}

/**
 * @brief parse the path of uri
 * @param dest the dest of filepath
 * @param base_path the dir of uri
 * @param uri the uri from the client request
 * @param destsize the size of filepath
 * @return filename: the request filename from client 
 */
const char* get_path_from_uri(char *dest, const char *base_path, const char *uri, size_t destsize)
{
    const size_t base_pathlen = strlen(base_path);
    size_t pathlen = strlen(uri);

    const char *quest = strchr(uri, '?');
    if (quest) {
        pathlen = MIN(pathlen, quest - uri);
    }
    const char *hash = strchr(uri, '#');
    if (hash) {
        pathlen = MIN(pathlen, hash - uri);
    }

    if (base_pathlen + pathlen + 1 > destsize)  /* Full path string won't fit into destination buffer */
        return NULL; 
    strcpy(dest, base_path);                    /* Construct full path (base + path) */
    strlcpy(dest + base_pathlen, uri, pathlen + 1);

    
    return dest + base_pathlen;                 /* Return pointer to path, skipping the base */
}
/**
 * @brief the default enrty of URI and the router of URIS
 * @param req the request for http_client
 * @return ESP_OK: the uri is right 
 * @return ESP_FAIL: the uri is error
 */
static esp_err_t default_urls_get_handler(httpd_req_t *req)
{
    char filepath[(ESP_VFS_PATH_MAX+1)*4];              //the path of spiffs
    const char *filename = get_path_from_uri(filepath, ((http_server_data_t *)req->user_ctx)->base_path,
                                             req->uri, sizeof(filepath));

    ESP_LOGI(HTTP_SERVER_TAG,"%s",filename);
    if (!filename)                                          //check the filename.
    {
        ESP_LOGE(HTTP_SERVER_TAG, "Filename is too long");  /* Respond with 500 Internal Server Error */
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Filename too long");
        return ESP_FAIL;
    }
    if(strcmp(filename, "/") == 0)
        return blank_html_get_handler(req);
    else if(strcmp(filename, "/index.html") == 0)
        return index_html_get_handler(req,filepath);
    else if(strcmp(filename, "/static/tw-gui.css") == 0)
        return style_css_get_handler(req,filepath);
    else if(strcmp(filename, "/static/tw-websocket.js") == 0)
        return script_js_get_handler(req,filepath);
    else if(strcmp(filename, "/static/tw-restful.js") == 0)
        return script_js_get_handler(req,filepath);
    else if(strcmp(filename, "/favicon.ico") == 0)
        return favicon_get_handler(req);
    else
    {
        ESP_LOGE(HTTP_SERVER_TAG, "Failed to stat file : %s", filepath);  /* Respond with 404 Not Found */
        httpd_resp_send_err(req, HTTPD_404_NOT_FOUND, "File does not exist");
        return ESP_FAIL;
    }
    return ESP_OK;
}
/*-----------------------------------------------------
 Note：REST API Configure
-----------------------------------------------------*/
/**
 * @brief extract http_client's post message by json
 * @param req the request for http_client
 * @return the json message 
 */
static cJSON *handle_request_message(httpd_req_t *req)
{
    int total_len = req->content_len;
    int cur_len = 0;
    char *buf = ((http_server_data_t *)(req->user_ctx))->scratch;
    int received = 0;
    if (total_len >= SCRATCH_BUFSIZE) /* Respond with 500 Internal Server Error */
    {
        httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "content too long");
        return NULL;
    }
    while (cur_len < total_len) {
        received = httpd_req_recv(req, buf + cur_len, total_len);
        if (received <= 0)  /* Respond with 500 Internal Server Error */
        {    
            httpd_resp_send_err(req, HTTPD_500_INTERNAL_SERVER_ERROR, "Failed to post control value");
            return NULL;
        }
        cur_len += received;
    }
    buf[total_len] = '\0';
    cJSON * root = cJSON_Parse(buf);
    if(verify_ot_server_package(root) == ESP_OK)
        return cJSON_GetObjectItem(root,"content");
    else
        return NULL;
}
/*-----------------------------------------------------
 Note：Openthread Discover
-----------------------------------------------------*/
/**
 * @brief a handler of client requests the available thread networks by http_get way
 * @param req the request for http_client
 * @return ESP_OK: type is right 
 * @return ESP_FAIL: type is error
 */
static esp_err_t thread_scan_networks_get_handler(httpd_req_t *req)
{

    httpd_resp_set_type(req, "application/json");
    cJSON *json_ret = encode_available_thread_networks_package(); /* encode the package */
    const char *send_msg = cJSON_Print(json_ret);

#if PRINT_LOG == 1
     ESP_LOGI(HTTP_SERVER_TAG,"send: %s\r\n",send_msg);
#endif 
    httpd_resp_sendstr(req, send_msg);

    free((void *)send_msg);
    cJSON_Delete(json_ret);
    return ESP_OK;
        
}

/*-----------------------------------------------------
 Note：Openthread Jion
-----------------------------------------------------*/
/**
 * @brief a handler of client requests to join the thread network by http_post way
 * @param req the request for http_client
 * @return ESP_OK: type is right 
 * @return ESP_FAIL: type is error
 */
static esp_err_t thread_join_network_post_handler(httpd_req_t *req)
{
    cJSON *root = handle_request_message(req);        /* obtain the json for network which client wants to join */
    if(!root)
    {
        ESP_LOGW(HTTP_SERVER_TAG,"parsing package error.");
        return ESP_FAIL;
    }
    ESP_LOGI(HTTP_SERVER_TAG,"%s",cJSON_Print(root));
    return ESP_OK;
}
/*-----------------------------------------------------
 Note：Openthread Form
-----------------------------------------------------*/
static esp_err_t thread_form_network_post_handler(httpd_req_t *req)
{
    cJSON * root = handle_request_message(req);
    if(!root)
    {
        ESP_LOGW(HTTP_SERVER_TAG,"parsing package error.");
        return ESP_FAIL;
    }
       
#if PRINT_LOG == 1
    ESP_LOGI(HTTP_SERVER_TAG,"receive: %s",cJSON_Print(root));
#endif
    cJSON *resp = form_openthread_network(root);
    const char *send_msg = cJSON_Print(resp);
    httpd_resp_sendstr(req, send_msg);

#if PRINT_LOG == 1
    ESP_LOGI(HTTP_SERVER_TAG,"send: %s",send_msg);
#endif
    free((void *)send_msg);
    cJSON_Delete(resp);
    cJSON_Delete(root);
    return ESP_OK;
}   
/*-----------------------------------------------------
 Note：Openthread Status
-----------------------------------------------------*/
/**
 * @brief response the thread status to client by get
 * @param req the request for http_client
 * @return ESP_OK: response is right 
 * @return ESP_FAIL: response is error
 */
static esp_err_t thread_status_get_handler(httpd_req_t *req)
{
    httpd_resp_set_type(req, "application/json");
    cJSON * json_ret = encode_thread_status_package();    /* encode json package */    
    const char *send_msg = cJSON_Print(json_ret);

#if PRINT_LOG == 1
    ESP_LOGI(HTTP_SERVER_TAG,"send: %s\r\n",send_msg);
#endif 
    httpd_resp_sendstr(req, send_msg);

    free((void *)send_msg);
    cJSON_Delete(json_ret);

    return ESP_OK;
}

/*-----------------------------------------------------
 Note：Server Start
-----------------------------------------------------*/
/**
 * @brief Create an HTTP server and register an accessible URI
 * @param base_path the base path of spiffs 
 * @param host_ip the server ip, provided by the connected wifi, recorded by g_server.ip
 * @return ESP_OK:
 * @return ESP_FAIL: 
 */
static esp_err_t start_http_server(const char *host_ip)
{
    const char base_path[] = "/spiffs";

    strcpy(g_server.ip,host_ip);
    static http_server_data_t *server_data = NULL;
    //check the dir of spiffs
    if (strcmp(base_path, "/spiffs") != 0) {
        ESP_LOGE(HTTP_SERVER_TAG, "File server presently supports only '/spiffs' as base path");
        return ESP_ERR_INVALID_ARG;
    }
    //avoid to create server repeatly
    if (server_data) {
        ESP_LOGE(HTTP_SERVER_TAG, "Http server already started!");
        return ESP_ERR_INVALID_STATE;
    }
    
    server_data = calloc(1, sizeof(http_server_data_t));   //malloc the buffer of server
    if (!server_data) {
        ESP_LOGE(HTTP_SERVER_TAG, "Failed to allocate memory for server data");
        return ESP_ERR_NO_MEM;
    }
    strlcpy(server_data->base_path, base_path,sizeof(server_data->base_path)); //take the path of spiffs in flash as the root directory of the server
    
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();

    //Use the URI wildcard matching function to allow the same handler to respond to multiple different target URIs that match the wildcard scheme
    config.uri_match_fn = httpd_uri_match_wildcard;
    ESP_LOGI(HTTP_SERVER_TAG, "task priority size: %d", config.task_priority);
    config.stack_size = 10240;                                          //expand the stack size to fit file transmission
    g_server.port=config.server_port;
    //start http_server
    if (httpd_start(&g_server.handle, &config) != ESP_OK) {
        ESP_LOGE(HTTP_SERVER_TAG, "Failed to start file server!");
        return ESP_FAIL;
    }
    httpd_uri_t default_uris_get = {
        .uri       = "/*",  // Match all URIs of type /path/to/file
        .method    = HTTP_GET,
        .handler   = default_urls_get_handler,
        .user_ctx  = server_data    // Pass server data as context
    };
    httpd_uri_t thread_status_uris_get = {
        .uri        = "/thread/api/status",
        .method     = HTTP_GET,
        .handler    = thread_status_get_handler,
        .user_ctx   = server_data
    };
    httpd_uri_t thread_scan_network_uris_get = {
        .uri        = "/thread/api/scan",
        .method     = HTTP_GET,
        .handler    = thread_scan_networks_get_handler,
        .user_ctx   = server_data
    };
    httpd_uri_t thread_join_network_uris_post = {
        .uri        = "/thread/api/scan/join",
        .method     = HTTP_POST,
        .handler    = thread_join_network_post_handler,
        .user_ctx   = server_data
    };
    httpd_uri_t thread_form_network_uris_post = {
        .uri        = "/thread/api/form",
        .method     = HTTP_POST,
        .handler    = thread_form_network_post_handler,
        .user_ctx   = server_data
    };
    //httpd_register_uri_handler(g_server.handle, &webSocket);            //care for the order
    httpd_register_uri_handler(g_server.handle, &thread_status_uris_get); 
    httpd_register_uri_handler(g_server.handle, &thread_scan_network_uris_get); 
    httpd_register_uri_handler(g_server.handle, &thread_join_network_uris_post); 
    httpd_register_uri_handler(g_server.handle, &thread_form_network_uris_post); 
    httpd_register_uri_handler(g_server.handle, &default_uris_get);
    //tip: login address
    ESP_LOGI(HTTP_SERVER_TAG,"%s\r\n","<=======================server start========================>");
    ESP_LOGI(HTTP_SERVER_TAG,"http://%s:%d/index.html\r\n",g_server.ip,g_server.port);
    ESP_LOGI(HTTP_SERVER_TAG,"%s\r\n","<===========================================================>");
    return ESP_OK;
}

void connect_handler(void* arg, esp_event_base_t event_base,
                            int32_t event_id, void* event_data)
{
    httpd_handle_t* server = (httpd_handle_t*) arg;
    if (*server == NULL) {
        ESP_LOGI(HTTP_SERVER_TAG, "Starting webserver");
        *server = (httpd_handle_t*) start_http_server(g_server.ip);
    }
   
}

/*-----------------------------------------------------
 Note：Server Stop
-----------------------------------------------------*/
void stop_httpserver(httpd_handle_t server)
{
    httpd_stop(server);                     // Stop the httpd server
}

void disconnect_handler(void* arg, esp_event_base_t event_base,
                               int32_t event_id, void* event_data)
{
    httpd_handle_t* server = (httpd_handle_t*) arg;
    if (*server) {
        ESP_LOGI(HTTP_SERVER_TAG, "Stopping httpserver");
        stop_httpserver(*server);
        *server = NULL;
    }
}

/*-----------------------------------------------------
 Note：FreeRTOS task
-----------------------------------------------------*/
static void ot_task_server(void *arg)
{
    esp_netif_t *netif = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
    esp_netif_ip_info_t ip_info;
    char ipv4_address[SERVER_IPV4_LEN]; 
    esp_netif_get_ip_info(netif,&ip_info);
    sprintf((char *)ipv4_address,IPSTR,IP2STR(&ip_info.ip));
    start_http_server((char *)ipv4_address);
    vTaskDelete(NULL);
}

void esp_otbr_start_server(void)
{
    xTaskCreate(ot_task_server, "ot_br_server", 20480, NULL, 4, NULL);  
}