idf_component_register(SRCS "esp_mp_tansceiver.c"
                       INCLUDE_DIRS "."
                       REQUIRES ieee802154 nvs_flash vfs esp_event driver)
