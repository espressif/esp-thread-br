/*
 * SPDX-FileCopyrightText: 2021-2023 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "esp_ot_cli_extension.h"
#include "esp_check.h"
#include "esp_console.h"
#include "esp_openthread.h"
#include "esp_ot_br_lib_compati_check.h"
#include "esp_ot_curl.h"
#include "esp_ot_dns64.h"
#include "esp_ot_heap_diag.h"
#include "esp_ot_ip.h"
#include "esp_ot_loglevel.h"
#include "esp_ot_nvs_diag.h"
#include "esp_ot_ota_commands.h"
#include "esp_ot_rcp_commands.h"
#include "esp_ot_tcp_socket.h"
#include "esp_ot_udp_socket.h"
#include "esp_ot_wifi_cmd.h"
#include "freertos/FreeRTOS.h"
#include "freertos/portmacro.h"
#include "freertos/task.h"
#include "openthread/cli.h"

static esp_err_t register_ot_ext_command(const char *command, const char *help, esp_console_cmd_func_t handler)
{
    const esp_console_cmd_t cmd = {
        .command = command,
        .help = help,
        .hint = NULL,
        .func = handler,
    };
    return esp_console_cmd_register(&cmd);
}

static esp_err_t esp_ot_console_command_init_without_openthread(void)
{
    ESP_RETURN_ON_ERROR(register_ot_ext_command("curl", "Fetch HTTP/HTTPS page content", esp_openthread_process_curl),
                        OT_EXT_CLI_TAG, "Failed to register command: curl");
    ESP_RETURN_ON_ERROR(
        register_ot_ext_command("heapdiag", "Heap diagnostics and daemon control", esp_ot_process_heap_diag),
        OT_EXT_CLI_TAG, "Failed to register command: heapdiag");
    ESP_RETURN_ON_ERROR(register_ot_ext_command("loglevel", "Set ESP log level by tag", esp_ot_process_logset),
                        OT_EXT_CLI_TAG, "Failed to register command: loglevel");
#if CONFIG_OPENTHREAD_NVS_DIAG
    ESP_RETURN_ON_ERROR(
        register_ot_ext_command("nvsdiag", "NVS diagnostics and daemon control", esp_ot_process_nvs_diag),
        OT_EXT_CLI_TAG, "Failed to register command: nvsdiag");
#endif // CONFIG_OPENTHREAD_NVS_DIAG
#if CONFIG_OPENTHREAD_CLI_OTA
    ESP_RETURN_ON_ERROR(
        register_ot_ext_command("ota", "Download and apply OTA image", esp_openthread_process_ota_command),
        OT_EXT_CLI_TAG, "Failed to register command: ota");
#endif // CONFIG_OPENTHREAD_CLI_OTA
    ESP_RETURN_ON_ERROR(register_ot_ext_command("tcpsockclient", "TCP client helper", esp_ot_process_tcp_client),
                        OT_EXT_CLI_TAG, "Failed to register command: tcpsockclient");
    ESP_RETURN_ON_ERROR(register_ot_ext_command("tcpsockserver", "TCP server helper", esp_ot_process_tcp_server),
                        OT_EXT_CLI_TAG, "Failed to register command: tcpsockserver");
    ESP_RETURN_ON_ERROR(register_ot_ext_command("udpsockclient", "UDP client helper", esp_ot_process_udp_client),
                        OT_EXT_CLI_TAG, "Failed to register command: udpsockclient");
    ESP_RETURN_ON_ERROR(register_ot_ext_command("udpsockserver", "UDP server helper", esp_ot_process_udp_server),
                        OT_EXT_CLI_TAG, "Failed to register command: udpsockserver");
#if CONFIG_OPENTHREAD_BR_LIB_CHECK
    ESP_RETURN_ON_ERROR(register_ot_ext_command("brlibcheck", "Check BR netif ABI compatibility",
                                                esp_openthread_process_br_lib_compatibility_check),
                        OT_EXT_CLI_TAG, "Failed to register command: brlibcheck");
#endif // CONFIG_OPENTHREAD_BR_LIB_CHECK
    return ESP_OK;
}

static esp_err_t esp_ot_console_command_init_with_openthread(void)
{
#if CONFIG_OPENTHREAD_DNS64_CLIENT
    ESP_RETURN_ON_ERROR(
        register_ot_ext_command("dns64server", "Set DNS64 server address", esp_openthread_process_dns64_server),
        OT_EXT_CLI_TAG, "Failed to register command: dns64server");
#endif // CONFIG_OPENTHREAD_DNS64_CLIENT
    ESP_RETURN_ON_ERROR(register_ot_ext_command("ip", "Print/add/delete IPv6 addresses", esp_ot_process_ip),
                        OT_EXT_CLI_TAG, "Failed to register command: ip");
    ESP_RETURN_ON_ERROR(
        register_ot_ext_command("mcast", "Join or leave IPv6 multicast group", esp_ot_process_mcast_group),
        OT_EXT_CLI_TAG, "Failed to register command: mcast");
#if CONFIG_OPENTHREAD_CLI_WIFI
    ESP_RETURN_ON_ERROR(register_ot_ext_command("wifi", "Manage Wi-Fi connection for BR", esp_ot_process_wifi_cmd),
                        OT_EXT_CLI_TAG, "Failed to register command: wifi");
#endif // CONFIG_OPENTHREAD_CLI_WIFI
    return ESP_OK;
}

#if CONFIG_OPENTHREAD_RCP_COMMAND
static const otCliCommand kOtCommands[] = {
    {"otrcp", esp_openthread_process_rcp_command},
};
#endif // CONFIG_OPENTHREAD_RCP_COMMAND

esp_err_t esp_cli_custom_command_init_without_openthread(void)
{
    ESP_RETURN_ON_ERROR(esp_ot_heap_diag_init(), OT_EXT_CLI_TAG, "Failed to initialize heapdiag");
    ESP_RETURN_ON_ERROR(esp_ot_console_command_init_without_openthread(), OT_EXT_CLI_TAG,
                        "Failed to register extension commands without OpenThread");
    return ESP_OK;
}

esp_err_t esp_cli_custom_command_init_with_openthread(void)
{
#if CONFIG_OPENTHREAD_CLI_WIFI
    ESP_RETURN_ON_ERROR(esp_ot_wifi_config_init(), OT_EXT_CLI_TAG, "Failed to initialize Wi-Fi command config");
#endif
    ESP_RETURN_ON_ERROR(esp_ot_console_command_init_with_openthread(), OT_EXT_CLI_TAG,
                        "Failed to register extension commands with OpenThread");
#if CONFIG_OPENTHREAD_RCP_COMMAND
    otInstance *instance = esp_openthread_get_instance();
    ESP_RETURN_ON_FALSE(instance != NULL, ESP_ERR_INVALID_STATE, OT_EXT_CLI_TAG, "OpenThread instance is not ready");
    otCliSetUserCommands(kOtCommands, (sizeof(kOtCommands) / sizeof(kOtCommands[0])), instance);
#endif // CONFIG_OPENTHREAD_RCP_COMMAND
    return ESP_OK;
}

void esp_cli_custom_command_init()
{
    ESP_ERROR_CHECK(esp_cli_custom_command_init_without_openthread());
    ESP_ERROR_CHECK(esp_cli_custom_command_init_with_openthread());
}
