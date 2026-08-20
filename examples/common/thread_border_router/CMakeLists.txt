set(srcs "src/border_router_launch.c")
set(requires esp_ot_cli_extension openthread protocol_examples_common vfs esp_wifi esp_eth esp_rcp_update ot_examples_common esp_event esp_netif mdns)
set(priv_requires)

if(CONFIG_OPENTHREAD_BR_EXTERNAL_COMMISSIONER)
    list(APPEND srcs "src/esp_openthread_ext_comm_discovery.c")
    list(APPEND priv_requires heap)
endif()

if(CONFIG_OPENTHREAD_CLI_OTA)
    list(APPEND requires esp_http_client esp_br_http_ota)
endif()

idf_component_register(SRCS "${srcs}"
                       INCLUDE_DIRS "include"
                       REQUIRES ${requires}
                       PRIV_REQUIRES ${priv_requires}
)

if(CONFIG_OPENTHREAD_BR_SOFTAP_SETUP)
    idf_component_optional_requires(PRIVATE esp_ot_br_server)
endif()

if(CONFIG_OPENTHREAD_BR_EXTERNAL_COMMISSIONER)
    idf_component_optional_requires(PRIVATE openthread_br)
endif()
