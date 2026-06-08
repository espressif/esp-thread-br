/*
 * SPDX-FileCopyrightText: 2025 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */
#include <stdio.h>
#include <string.h>

#include "sdkconfig.h"

#include "esp_check.h"
#include "esp_err.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_openthread.h"
#include "esp_openthread_border_router.h"
#include "esp_openthread_netif_glue.h"
#include "esp_openthread_types.h"
#include "esp_ot_config.h"
#include "esp_ot_ota_commands.h"
#include "esp_ot_wifi_cmd.h"
#include "esp_spiffs.h"
#include "esp_vfs_eventfd.h"
#include "esp_wifi.h"
#include "mdns.h"
#include "nvs_flash.h"
#include "driver/uart.h"
#include "freertos/FreeRTOS.h"

#include "border_router_launch.h"
#include "border_router_m5tab5.h"
#include "esp_br_web.h"

#define TAG "esp_ot_br"

extern const uint8_t server_cert_pem_start[] asm("_binary_ca_cert_pem_start");
extern const uint8_t server_cert_pem_end[] asm("_binary_ca_cert_pem_end");

static esp_err_t init_spiffs(void)
{
#if CONFIG_AUTO_UPDATE_RCP
    esp_vfs_spiffs_conf_t rcp_fw_conf = {.base_path = "/" CONFIG_RCP_PARTITION_NAME,
                                         .partition_label = CONFIG_RCP_PARTITION_NAME,
                                         .max_files = 10,
                                         .format_if_mount_failed = false};
    ESP_RETURN_ON_ERROR(esp_vfs_spiffs_register(&rcp_fw_conf), TAG, "Failed to mount rcp firmware storage");
#endif
#if CONFIG_OPENTHREAD_BR_START_WEB
    esp_vfs_spiffs_conf_t web_server_conf = {
        .base_path = "/spiffs", .partition_label = "web_storage", .max_files = 10, .format_if_mount_failed = false};
    ESP_RETURN_ON_ERROR(esp_vfs_spiffs_register(&web_server_conf), TAG, "Failed to mount web storage");
#endif
    return ESP_OK;
}

static void wifi_tx_power_event_handler(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    // Cap the C6's Wi-Fi TX power to limit peak current draw, preventing brownout when running
    // from battery. Units are 0.25 dBm; 8 => 2 dBm (the minimum the driver accepts). Reapplied
    // on every AP/STA start since a stop/start cycle resets it.
    esp_err_t err = esp_wifi_set_max_tx_power(8);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "Failed to set Wi-Fi max TX power: %s", esp_err_to_name(err));
    }
}

void app_main(void)
{
    // Used eventfds:
    // * netif
    // * task queue
    // * border router
    size_t max_eventfd = 3;

#if CONFIG_OPENTHREAD_RADIO_SPINEL_SPI
    // * SpiSpinelInterface (The Spi Spinel Interface needs an eventfd.)
    max_eventfd++;
#endif
#if CONFIG_OPENTHREAD_RADIO_TREL
    // * TREL reception (The Thread Radio Encapsulation Link needs an eventfd for reception.)
    max_eventfd++;
#endif
    esp_vfs_eventfd_config_t eventfd_config = {
        .max_fds = max_eventfd,
    };

    esp_openthread_config_t openthread_config = {
        .netif_config = ESP_NETIF_DEFAULT_OPENTHREAD(),
        .platform_config =
            {
                .radio_config = ESP_OPENTHREAD_DEFAULT_RADIO_CONFIG(),
                .host_config = ESP_OPENTHREAD_DEFAULT_HOST_CONFIG(),
                .port_config = ESP_OPENTHREAD_DEFAULT_PORT_CONFIG(),
            },
    };
    esp_rcp_update_config_t rcp_update_config = ESP_OPENTHREAD_RCP_UPDATE_CONFIG();
    ESP_ERROR_CHECK(esp_vfs_eventfd_register(&eventfd_config));

    ESP_ERROR_CHECK(nvs_flash_init());
    ESP_ERROR_CHECK(init_spiffs());
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());

#if CONFIG_EXAMPLE_CONNECT_ETHERNET || !CONFIG_EXAMPLE_CONNECT_WIFI
#error Ethernet is not supported on M5Stack. Please use Wi-Fi instead.
#endif

#if CONFIG_OPENTHREAD_RADIO_SPINEL_SPI
// TODO: Support configuring the M5Stack's Radio Spinel to work in SPI mode
#error Radio Spinel over SPI is not supported on M5Stack. Use UART instead.
#endif

    ESP_ERROR_CHECK(mdns_init());
    ESP_ERROR_CHECK(mdns_hostname_set("esp-ot-br"));
#if CONFIG_OPENTHREAD_CLI_OTA
    esp_set_ota_server_cert((char *)server_cert_pem_start);
#endif

#if CONFIG_OPENTHREAD_BR_START_WEB
    esp_br_web_start("/spiffs");
#endif

    // Power on the on-board ESP32-C6 Wi-Fi co-processor before the Wi-Fi / esp-hosted stack
    // starts. On the Tab5 the C6 power rail is gated by an IO expander; without this the
    // esp-hosted SDIO probe of the C6 times out.
    ESP_ERROR_CHECK(border_router_m5tab5_enable_wifi_power());

    // Cap Wi-Fi TX power whenever the SoftAP or STA interface starts (battery brownout guard).
    ESP_ERROR_CHECK(
        esp_event_handler_instance_register(WIFI_EVENT, WIFI_EVENT_AP_START, wifi_tx_power_event_handler, NULL, NULL));
    ESP_ERROR_CHECK(
        esp_event_handler_instance_register(WIFI_EVENT, WIFI_EVENT_STA_START, wifi_tx_power_event_handler, NULL, NULL));

    launch_openthread_border_router(&openthread_config, &rcp_update_config);
    ESP_ERROR_CHECK(border_router_m5tab5_init());
}
