idf_component_register(SRC_DIRS src
                       INCLUDE_DIRS include
                       REQUIRES 
                            json
                            mdns 
                            fatfs
                            spiffs
                            esp_eth 
                            nvs_flash 
                            openthread 
                            esp_http_server
                            extension_command
                            protocol_examples_common 
                        EMBED_FILES 
                            "favicon.ico"
                       )
                       
spiffs_create_partition_image(web_storage ${CMAKE_CURRENT_SOURCE_DIR}/www_esp_openthread_com FLASH_IN_PROJECT)