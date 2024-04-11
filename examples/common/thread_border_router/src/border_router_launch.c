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

static esp_openthread_platform_config_t s_openthread_platform_config;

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

lv_obj_t *epskc_btn = NULL;
lv_obj_t *epskc_label = NULL;

static void epskc_event_cb(lv_event_t *e)
{
    lv_obj_set_style_bg_color(epskc_btn, lv_color_hex(0xff0000), LV_PART_MAIN);
    eps_openthread_generate_epskc();
    lv_label_set_text(epskc_label, epskc_str);
}

extern const lv_font_t lv_font_montserrat_24;
void add_epskc(void)
{
    epskc_btn = lv_btn_create(lv_scr_act());                                /*Add a button the current screen*/
    lv_obj_set_size(epskc_btn, 200, 80);                                    /*Set its size*/
    lv_obj_center(epskc_btn);                                               /*Set its position*/
    lv_obj_add_event_cb(epskc_btn, epskc_event_cb, LV_EVENT_CLICKED, NULL); /*Assign a callback to the button*/

    epskc_label = lv_label_create(epskc_btn);         /*Add a label to the button*/
    lv_label_set_text(epskc_label, "generate epskc"); /*Set the labels text*/
    lv_obj_set_style_text_font(epskc_label, &lv_font_montserrat_24, LV_PART_MAIN);
    lv_obj_center(epskc_label);
}

void config_box(void)
{
    // start ui
    bsp_display_lock(0);
    add_epskc();
    bsp_display_unlock();
}

static void ot_epskc_change_callback(otChangedFlags changed_flags, void *ctx)
{
    static bool is_configed = false;
    otInstance *instance = esp_openthread_get_instance();
    otDeviceRole role = otThreadGetDeviceRole(instance);
    if ((role == OT_DEVICE_ROLE_LEADER || role == OT_DEVICE_ROLE_ROUTER) && (!is_configed)) {
        config_box();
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

static void ot_task_worker(void *ctx)
{
    esp_netif_config_t cfg = ESP_NETIF_DEFAULT_OPENTHREAD();
    esp_netif_t *openthread_netif = esp_netif_new(&cfg);

    assert(openthread_netif != NULL);

    // Initialize the OpenThread stack
    esp_openthread_register_rcp_failure_handler(rcp_failure_handler);
    erase_all_settings();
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
    bsp_i2c_init();
    bsp_display_start();
    bsp_display_backlight_on();
    xTaskCreate(ot_task_worker, "ot_br_main", 6144, xTaskGetCurrentTaskHandle(), 5, NULL);
}
