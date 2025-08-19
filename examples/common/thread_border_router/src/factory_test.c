#include "border_router_launch.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "esp_ot_cli_extension.h"
#include "esp_rcp_update.h"
#include "esp_vfs_eventfd.h"
#include "esp_wifi_types.h"
#include "freertos/FreeRTOS.h"
#include "freertos/projdefs.h"
#include "freertos/task.h"
#include "openthread/backbone_router_ftd.h"
#include "openthread/tasklet.h"
#include "openthread/thread_ftd.h"
#include "esp_openthread_lock.h"

#include "esp_event.h"
#include "esp_log.h"
#include "esp_wifi.h"
#include "nvs_flash.h"

static void tbr_factory_test_wifi_scan(void)
{
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));

    uint16_t number = 10;
    wifi_ap_record_t ap_info[10];
    uint16_t ap_count = 0;
    memset(ap_info, 0, sizeof(ap_info));


    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_start());

    esp_wifi_scan_start(NULL, true);

    ESP_ERROR_CHECK(esp_wifi_scan_get_ap_num(&ap_count));
    ESP_ERROR_CHECK(esp_wifi_scan_get_ap_records(&number, ap_info));
    printf("Total %d Wi-Fi APs scanned\r\n", ap_count);
    printf("| ID  |        SSID           |  RSSI  |  Channel |\r\n");
    printf("+-----+-----------------------+--------+----------+\r\n");
    char format[21];
    memset(format, 32, sizeof(format));
    for (int i = 0; (i < 10) && (i < ap_count); i++) {
        for (int j = 0; j < 20 && j < strlen((char *)ap_info[i].ssid); j++) format[j] = ap_info[i].ssid[j];
        format[20] = '\0';
        printf("| %2d  |   %s|  %4d  |   %2d     |\r\n", i, format, ap_info[i].rssi, ap_info[i].primary);
        memset(format, 32, sizeof(format));
    }
    printf("Done\r\n");
    if (ap_count) {
        printf("|  Detected Wi-Fi networks  |\r\n\r\n");
    }

}

void printf_extaddr(uint8_t *ptr, uint8_t len)
{
    for(uint8_t i = 0; i < len; i++) {
        printf("%02x", ptr[i]);
    }
}

void HandleActiveScanResult(otActiveScanResult *aResult, void *aContext)
{
    static uint8_t once = 1;
    if (aResult == NULL)
    {
        if (once > 1)
        {
            once = 0;
            printf("%s\n", "|  Detected Thread networks  |");
        }
        printf("%s\n", "++------------------------------------------------------------------------++");
        printf("%s\n", "|       ESP-Thread-BR SDK: https://github.com/espressif/esp-thread-br      |");
        printf("%s\n", "++------------------------------------------------------------------------++");
        return;
    }

    printf("| %04x | ", aResult->mPanId);
    printf_extaddr(aResult->mExtAddress.m8, sizeof(aResult->mExtAddress.m8));
    printf(" | %2u ", aResult->mChannel);
    printf("| %3d ", aResult->mRssi);
    printf("| %3u |", aResult->mLqi);
    printf("\n");
    if (once)
        once++;

    return;
}

static void tbr_factory_test_ot_scan(void)
{
    printf("| PAN  | MAC Address      | Ch | dBm | LQI |\n");

    esp_openthread_lock_acquire(portMAX_DELAY);
    otLinkActiveScan(esp_openthread_get_instance(), 0, 0, HandleActiveScanResult, NULL);
    esp_openthread_lock_release();
}

static void ot_factory_test(void *ctx)
{

    tbr_factory_test_wifi_scan();
    tbr_factory_test_ot_scan();
    while (1) {
        vTaskDelay(pdMS_TO_TICKS(3000));
    }
}

void launch_tbr_factory_test(void)
{
    xTaskCreate(ot_factory_test, "ot_factory_test", 8192, NULL, 3, NULL);
}