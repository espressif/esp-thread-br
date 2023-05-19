set(SRCS "esp_mp_adapter.c" "openthread/esp_ot_br.c" "zigbee/esp_zb_switch.c" "zigbee/switch_driver.c")
set(INCLUDES "." openthread zigbee)

idf_component_register(SRCS "${SRCS}"
                       INCLUDE_DIRS "${INCLUDES}"
                       REQUIRES esp_zb_sdk openthread nvs_flash protocol_examples_common esp_coex)
