/*
 * SPDX-FileCopyrightText: 2021-2022 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: CC0-1.0
 *
 */

#include "border_router_launch.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "esp_check.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_openthread.h"
#include "esp_openthread_border_router.h"
#include "esp_openthread_cli.h"
#include "esp_openthread_lock.h"
#include "esp_openthread_netif_glue.h"
#include "esp_openthread_types.h"
#include "esp_ot_cli_extension.h"
#include "esp_rcp_update.h"
#include "esp_vfs_eventfd.h"
#include "freertos/FreeRTOS.h"
#include "freertos/projdefs.h"
#include "freertos/task.h"
#include "openthread/backbone_router_ftd.h"
#include "openthread/border_router.h"
#include "openthread/cli.h"
#include "openthread/dataset_ftd.h"
#include "openthread/error.h"
#include "openthread/instance.h"
#include "openthread/ip6.h"
#include "openthread/logging.h"
#include "openthread/platform/radio.h"
#include "openthread/tasklet.h"
#include "openthread/thread_ftd.h"

#if CONFIG_OPENTHREAD_BR_AUTO_START
#include "esp_wifi.h"
#include "protocol_examples_common.h"
#endif

#define TAG "esp_ot_br"
#define RCP_VERSION_MAX_SIZE 100

#include "lvgl.h"
#include "bsp/esp-box-3.h"
#include "openthread/border_agent.h"
#include "gui/ui_for_br.h"

static esp_openthread_platform_config_t s_openthread_platform_config;
static void erase_all_settings(void);
static char s_wifi_ipv4_address[16];
static char s_br_web[40] = "";

#if CONFIG_OPENTHREAD_BR_AUTO_UPDATE_RCP
static void update_rcp(void)
{
    // Deinit uart to transfer UART to the serial loader
    esp_openthread_rcp_deinit();
    if (esp_rcp_update() == ESP_OK) {
        esp_rcp_mark_image_verified(true);
    } else {
        esp_rcp_mark_image_verified(false);
    }
    esp_restart();
}

static void try_update_ot_rcp(const esp_openthread_platform_config_t *config)
{
    char internal_rcp_version[RCP_VERSION_MAX_SIZE];
    const char *running_rcp_version = otPlatRadioGetVersionString(esp_openthread_get_instance());

    if (esp_rcp_load_version_in_storage(internal_rcp_version, sizeof(internal_rcp_version)) == ESP_OK) {
        ESP_LOGI(TAG, "Internal RCP Version: %s", internal_rcp_version);
        ESP_LOGI(TAG, "Running  RCP Version: %s", running_rcp_version);
        if (strcmp(internal_rcp_version, running_rcp_version) == 0) {
            esp_rcp_mark_image_verified(true);
        } else {
            update_rcp();
        }
    } else {
        ESP_LOGI(TAG, "RCP firmware not found in storage, will reboot to try next image");
        esp_rcp_mark_image_verified(false);
        esp_restart();
    }
}
#endif // CONFIG_OPENTHREAD_BR_AUTO_UPDATE_RCP

static void rcp_failure_handler(void)
{
#if CONFIG_OPENTHREAD_BR_AUTO_UPDATE_RCP
    esp_rcp_mark_image_unusable();
    try_update_ot_rcp(&s_openthread_platform_config);
#endif // CONFIG_OPENTHREAD_BR_AUTO_UPDATE_RCP
    esp_rcp_reset();
}

static char epskc_str[10];
static char *eps_openthread_generate_epskc(void)
{
    uint32_t radom_epskc = esp_random() % 1000000000;

    for (int i = 0; i < 9; i++) {
        epskc_str[8 - i] = radom_epskc % 10 + '0';
        radom_epskc = radom_epskc / 10;
    }
    epskc_str[9] = '\0';
    esp_openthread_lock_acquire(portMAX_DELAY);

    if (otBorderAgentSetEphemeralKey(esp_openthread_get_instance(), epskc_str, 100000, 49160) != OT_ERROR_NONE) {
        ESP_LOGE(TAG, "Fail to generate ephemeral key");
    }
    esp_openthread_lock_release();
    return epskc_str;
}

// static void eps_openthread_clear_epskc(void)
// {
//     esp_openthread_lock_acquire(portMAX_DELAY);
//     otBorderAgentClearEphemeralKey(esp_openthread_get_instance());
//     esp_openthread_lock_release();
// }

lv_obj_t *epskc_generate_btn = NULL;
lv_obj_t *epskc_clear_btn = NULL;
lv_obj_t *epskc_label = NULL;
lv_obj_t *main_page = NULL;
lv_obj_t *epskc_page = NULL;
static bool is_espkc_page_created = false;
static void add_epskc_page(void);
static void display_epskc_page(void);

static void epskc_generate_cb(lv_event_t *e)
{
    bsp_display_lock(0);
    lv_obj_add_flag(main_page, LV_OBJ_FLAG_HIDDEN);
    bsp_display_unlock();
    eps_openthread_generate_epskc();
    if (!is_espkc_page_created) {
        is_espkc_page_created = true;
        add_epskc_page();
    } else {
        display_epskc_page();
    }
}

// static void epskc_clear_cb(lv_event_t *e)
// {
//     eps_openthread_clear_epskc();
//     bsp_display_lock(0);
//     lv_obj_add_flag(epskc_page, LV_OBJ_FLAG_HIDDEN);
//     lv_obj_clear_flag(main_page, LV_OBJ_FLAG_HIDDEN);
//     bsp_display_unlock();
// }

// static void reset_cb(lv_event_t *e)
// {
//     esp_restart();
// }

static void factoryreset_cb(lv_event_t *e)
{
    erase_all_settings();
    esp_restart();
}


static void add_epskc_page(void)
{
    bsp_display_lock(0);
    epskc_page = lv_obj_create(lv_scr_act());
    lv_obj_set_size(epskc_page, lv_obj_get_width(lv_scr_act()), lv_obj_get_height(lv_scr_act()));
    lv_obj_set_style_bg_color(epskc_page, lv_obj_get_style_bg_color(lv_scr_act(), LV_STATE_DEFAULT), LV_STATE_DEFAULT);
    lv_obj_center(epskc_page);

    // ESP_LOGO
    LV_IMG_DECLARE(esp_logo_tiny);
    lv_obj_t *img_logo = lv_img_create(epskc_page);
    lv_img_set_src(img_logo, &esp_logo_tiny);
    lv_obj_align(img_logo, LV_ALIGN_TOP_LEFT, 0, 0);
    lv_obj_t *img_text = lv_label_create(epskc_page);         
    lv_label_set_text(img_text, "Espressif"); 
    lv_obj_set_style_text_color(img_text, lv_color_black(), LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(img_text, &lv_font_montserrat_20, LV_PART_MAIN);
    lv_obj_align_to(img_text, img_logo, LV_ALIGN_OUT_RIGHT_MID, 5, 0);

    
    epskc_label = lv_label_create(epskc_page);      
    lv_label_set_text(epskc_label, epskc_str);
    lv_obj_set_style_text_color(epskc_label, lv_color_black(), LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(epskc_label, &lv_font_montserrat_48, LV_PART_MAIN);
    lv_obj_center(epskc_label);

    // epskc_clear_btn = lv_btn_create(epskc_page);                                
    // lv_obj_set_size(epskc_clear_btn, 80, 40);                                    
    // lv_obj_set_style_bg_color(epskc_clear_btn, lv_color_white(), LV_STATE_DEFAULT);
    // lv_obj_align_to(epskc_clear_btn, epskc_label, LV_ALIGN_OUT_BOTTOM_MID, 0, 40);                                             
    // lv_obj_add_event_cb(epskc_clear_btn, epskc_clear_cb, LV_EVENT_CLICKED, NULL);

    // lv_obj_t *epskc_clear_label = lv_label_create(epskc_clear_btn);        
    // lv_label_set_text(epskc_clear_label, "clear"); 
    // lv_obj_set_style_text_color(epskc_clear_label, lv_color_black(), LV_STATE_DEFAULT);
    // lv_obj_set_style_text_font(epskc_clear_label, &lv_font_montserrat_24, LV_PART_MAIN);
    // lv_obj_center(epskc_clear_label);

    lv_obj_clear_flag(epskc_page, LV_OBJ_FLAG_HIDDEN);
    bsp_display_unlock();
}

static void display_epskc_page(void)
{
    bsp_display_lock(0);
    lv_label_set_text(epskc_label, epskc_str); 
    lv_obj_clear_flag(epskc_page, LV_OBJ_FLAG_HIDDEN);
    bsp_display_unlock();
}

static void br_meshcop_e_publish_handler(void *args, esp_event_base_t base, int32_t event_id, void *data)
{
}

static void br_meshcop_e_remove_handler(void *args, esp_event_base_t base, int32_t event_id, void *data)
{
    bsp_display_lock(0);
    lv_obj_add_flag(epskc_page, LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(main_page, LV_OBJ_FLAG_HIDDEN);
    bsp_display_unlock();
}

void add_main_page(void)
{   
    esp_openthread_register_meshcop_e_handler(br_meshcop_e_publish_handler, MESHCOP_E_PUBLISH);
    esp_openthread_register_meshcop_e_handler(br_meshcop_e_remove_handler, MESHCOP_E_REMOVE);
    main_page = lv_obj_create(lv_scr_act());
    lv_obj_set_size(main_page, lv_obj_get_width(lv_scr_act()), lv_obj_get_height(lv_scr_act()));
    lv_obj_set_style_bg_color(main_page, lv_obj_get_style_bg_color(lv_scr_act(), LV_STATE_DEFAULT), LV_STATE_DEFAULT);
    lv_obj_center(main_page);

    // ESP logo
    LV_IMG_DECLARE(esp_logo_tiny);
    lv_obj_t *img_logo = lv_img_create(main_page);
    lv_img_set_src(img_logo, &esp_logo_tiny);
    lv_obj_align(img_logo, LV_ALIGN_TOP_LEFT, 0, 0);
    lv_obj_t *img_text = lv_label_create(main_page);         
    lv_label_set_text(img_text, "Espressif"); 
    lv_obj_set_style_text_color(img_text, lv_color_black(), LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(img_text, &lv_font_montserrat_20, LV_PART_MAIN);
    lv_obj_align_to(img_text, img_logo, LV_ALIGN_OUT_RIGHT_MID, 5, 0);


    // // Thread Border Router logo
    // lv_obj_t *thread_label = lv_label_create(main_page);         
    // lv_label_set_text(thread_label, "Thread"); 
    // lv_obj_set_style_text_color(thread_label, lv_color_black(), LV_STATE_DEFAULT);
    // lv_obj_set_style_text_font(thread_label, &lv_font_montserrat_32, LV_PART_MAIN);
    // lv_obj_align(thread_label, LV_ALIGN_CENTER, 0, -60);
    // lv_obj_t *br_label = lv_label_create(main_page);         
    // lv_label_set_text(br_label, "Border Router"); 
    // lv_obj_set_style_text_color(br_label, lv_color_black(), LV_STATE_DEFAULT);
    // lv_obj_set_style_text_font(br_label, &lv_font_montserrat_32, LV_PART_MAIN);
    // lv_obj_align_to(br_label, thread_label, LV_ALIGN_OUT_BOTTOM_MID, 0, 0);

    // epskc generation button
    epskc_generate_btn = lv_btn_create(main_page);                                
    lv_obj_set_size(epskc_generate_btn, 200, 50);                                    
    lv_obj_set_style_bg_color(epskc_generate_btn, lv_color_make(220, 220, 220), LV_STATE_DEFAULT);
    lv_obj_align(epskc_generate_btn, LV_ALIGN_CENTER, 0, -10);                              
    lv_obj_add_event_cb(epskc_generate_btn, epskc_generate_cb, LV_EVENT_CLICKED, NULL); 
    lv_obj_t *epskc_generate_label = lv_label_create(epskc_generate_btn);         
    lv_label_set_text(epskc_generate_label, "generate epskc"); 
    lv_obj_set_style_text_color(epskc_generate_label, lv_color_black(), LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(epskc_generate_label, &lv_font_montserrat_24, LV_PART_MAIN);
    lv_obj_center(epskc_generate_label);

    // br web
    lv_obj_t *br_web_label = lv_label_create(main_page);
    lv_label_set_text(br_web_label, s_br_web); 
    lv_obj_set_style_text_color(br_web_label, lv_color_black(), LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(br_web_label, &lv_font_montserrat_16, LV_PART_MAIN);
    lv_obj_align_to(br_web_label, epskc_generate_btn, LV_ALIGN_OUT_BOTTOM_MID, 0, 30);
    

    // // reset button
    // lv_obj_t *reset_btn = lv_btn_create(main_page);                                
    // lv_obj_set_size(reset_btn, 80, 20);                                  
    // lv_obj_set_style_bg_color(reset_btn, lv_color_white(), LV_STATE_DEFAULT);
    // lv_obj_align(reset_btn, LV_ALIGN_BOTTOM_RIGHT, 0, 0);                                               
    // lv_obj_add_event_cb(reset_btn, reset_cb, LV_EVENT_CLICKED, NULL); 
    // lv_obj_t *reset_label = lv_label_create(reset_btn);         
    // lv_label_set_text(reset_label, "reset"); 
    // lv_obj_set_style_text_color(reset_label, lv_color_make(255, 0, 0), LV_STATE_DEFAULT);
    // lv_obj_set_style_text_font(reset_label, &lv_font_montserrat_12, LV_PART_MAIN);
    // lv_obj_center(reset_label);

    // factoryreset button
    lv_obj_t *factoryreset_btn = lv_btn_create(main_page);                                
    lv_obj_set_size(factoryreset_btn, 80, 20);                                  
    lv_obj_set_style_bg_color(factoryreset_btn, lv_color_make(220, 220, 220), LV_STATE_DEFAULT);
    lv_obj_align(factoryreset_btn, LV_ALIGN_TOP_RIGHT, 0, 0);                                               
    lv_obj_add_event_cb(factoryreset_btn, factoryreset_cb, LV_EVENT_CLICKED, NULL); 
    lv_obj_t *factoryreset_label = lv_label_create(factoryreset_btn);         
    lv_label_set_text(factoryreset_label, "factoryreset"); 
    lv_obj_set_style_text_color(factoryreset_label, lv_color_make(255, 0, 0), LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(factoryreset_label, &lv_font_montserrat_12, LV_PART_MAIN);
    lv_obj_center(factoryreset_label);
}

void config_box(void)
{
    // start ui
    epskc_str[0] = '\0';
    bsp_display_lock(0);
    lv_obj_clean(lv_scr_act());
    add_main_page();
    bsp_display_unlock();
}

static void config_box_worker(void *ctx)
{
    while (!flag_ui_ready) {
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
    config_box();
    vTaskDelete(NULL);
}

static void ot_epskc_change_callback(otChangedFlags changed_flags, void *ctx)
{
    static bool is_configed = false;
    otInstance *instance = esp_openthread_get_instance();
    otDeviceRole role = otThreadGetDeviceRole(instance);
    if ((role == OT_DEVICE_ROLE_LEADER || role == OT_DEVICE_ROLE_ROUTER || role == OT_DEVICE_ROLE_CHILD) && (!is_configed)) {
        xTaskCreate(config_box_worker, "config_box", 2048, NULL, 5, NULL);
        is_configed = true;
    }
}

esp_err_t esp_openthread_state_epskc_init(otInstance *instance)
{
    ESP_RETURN_ON_FALSE(otSetStateChangedCallback(instance, ot_epskc_change_callback, NULL) == OT_ERROR_NONE, ESP_FAIL,
                        TAG, "Failed to install state change callback");
    return ESP_OK;
}

static void erase_all_settings(void)
{
    nvs_handle_t ot_nvs_handle;
    esp_err_t err = nvs_open("openthread", NVS_READWRITE, &ot_nvs_handle);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Failed to open NVS namespace (0x%x)", err);
        assert(0);
    }
    nvs_erase_all(ot_nvs_handle);
    nvs_close(ot_nvs_handle);
}

static void get_ip4_addr(void) {
    esp_netif_t *netif = esp_openthread_get_backbone_netif();
    esp_netif_ip_info_t ip_info;
    esp_netif_get_ip_info(netif, &ip_info);
    sprintf((char *)s_wifi_ipv4_address, IPSTR, IP2STR(&ip_info.ip));
    sprintf(s_br_web, "http://%s:80/index.html", s_wifi_ipv4_address);
}

static void ot_task_worker(void *ctx)
{
    esp_netif_config_t cfg = ESP_NETIF_DEFAULT_OPENTHREAD();
    esp_netif_t *openthread_netif = esp_netif_new(&cfg);

    assert(openthread_netif != NULL);

    // Initialize the OpenThread stack
    esp_openthread_register_rcp_failure_handler(rcp_failure_handler);
    ESP_ERROR_CHECK(esp_openthread_init(&s_openthread_platform_config));

    // Initialize border routing features
    esp_openthread_lock_acquire(portMAX_DELAY);
#if CONFIG_OPENTHREAD_BR_AUTO_UPDATE_RCP
    try_update_ot_rcp(&s_openthread_platform_config);
#endif
    ESP_ERROR_CHECK(esp_netif_attach(openthread_netif, esp_openthread_netif_glue_init(&s_openthread_platform_config)));

#if CONFIG_OPENTHREAD_LOG_LEVEL_DYNAMIC
    (void)otLoggingSetLevel(CONFIG_LOG_DEFAULT_LEVEL);
#endif

    esp_openthread_cli_init();
    ESP_ERROR_CHECK(esp_netif_set_default_netif(openthread_netif));
    esp_cli_custom_command_init();
#if CONFIG_OPENTHREAD_BR_AUTO_START
#if !CONFIG_EXAMPLE_CONNECT_WIFI && !CONFIG_EXAMPLE_CONNECT_ETHERNET
#error No backbone netif!
#endif
    esp_openthread_lock_release();
    ESP_ERROR_CHECK(example_connect());
#if CONFIG_EXAMPLE_CONNECT_WIFI
    ESP_ERROR_CHECK(esp_wifi_set_ps(WIFI_PS_NONE));
#endif
    esp_openthread_lock_acquire(portMAX_DELAY);
    esp_openthread_set_backbone_netif(get_example_netif());
    get_ip4_addr();
    ESP_ERROR_CHECK(esp_openthread_border_router_init());
    otBackboneRouterSetEnabled(esp_openthread_get_instance(), true);
    ESP_ERROR_CHECK(esp_openthread_state_epskc_init(esp_openthread_get_instance()));
    otOperationalDatasetTlvs dataset;
    otError error = otDatasetGetActiveTlvs(esp_openthread_get_instance(), &dataset);
    ESP_ERROR_CHECK(esp_openthread_auto_start((error == OT_ERROR_NONE) ? &dataset : NULL));
#endif // CONFIG_OPENTHREAD_BR_AUTO_START
    esp_openthread_lock_release();

    // Run the main loop
    esp_openthread_cli_create_task();
    esp_openthread_launch_mainloop();

    // Clean up
    esp_netif_destroy(openthread_netif);
    esp_vfs_eventfd_unregister();
    esp_openthread_netif_glue_deinit();
    esp_rcp_update_deinit();
    vTaskDelete(NULL);
}

void launch_openthread_border_router(const esp_openthread_platform_config_t *platform_config,
                                     const esp_rcp_update_config_t *update_config)
{
    s_openthread_platform_config = *platform_config;
    ESP_ERROR_CHECK(esp_rcp_update_init(update_config));
    ESP_ERROR_CHECK(ui_for_br_start());
    // vTaskDelay(pdMS_TO_TICKS(5000));
    xTaskCreate(ot_task_worker, "ot_br_main", 6144, xTaskGetCurrentTaskHandle(), 5, NULL);
}
