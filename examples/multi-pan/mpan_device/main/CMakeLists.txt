set(SRCS "esp_mp_device.c" "openthread/esp_ot_cli.c" "zigbee/esp_zb_light.c" "zigbee/light_driver.c")
set(INCLUDES "." openthread zigbee)

idf_component_register(SRCS "${SRCS}"
                       INCLUDE_DIRS "${INCLUDES}"
                       REQUIRES esp_zb_sdk openthread nvs_flash)
