set(requires esp_ot_cli_extension openthread protocol_examples_common esp_wifi esp_netif esp_event esp_timer lwip esp_rcp_update m5stack_tab5 sensor_bmi270 esp_driver_i2c qrcode esp_app_format)

if(CONFIG_OPENTHREAD_CLI_OTA)
    list(APPEND requires esp_http_client esp_br_http_ota)
endif()

set(extra_include_dirs
    $ENV{IDF_PATH}/components/openthread/private_include)

idf_component_register(SRC_DIRS "src"
                       INCLUDE_DIRS "include" "private_include" "${extra_include_dirs}"
                       REQUIRES "${requires}"
)

idf_component_optional_requires(PRIVATE esp_ot_br_server)
