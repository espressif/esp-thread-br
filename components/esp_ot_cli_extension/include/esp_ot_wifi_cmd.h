/*
 * SPDX-FileCopyrightText: 2021-2022 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#pragma once

#include "esp_netif.h"
#include "esp_wifi.h"

#include <openthread/error.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    OT_WIFI_DISCONNECTED,
    OT_WIFI_CONNECTED,
    OT_WIFI_RECONNECTING,
} esp_ot_wifi_state_t;

/**
 * @brief User command "wifi" process.
 *
 */
otError esp_ot_process_wifi_cmd(void *aContext, uint8_t aArgsLength, char *aArgs[]);

/**
 * @brief This function sets or clears the border router initialization flag.
 *
 * @param[in]   initialized  border router is or not initialized.
 */
void esp_ot_wifi_border_router_init_flag_set(bool initialized);

/**
 * @brief This function connects to Wi-Fi.
 *
 * @param[in]   ssid        ssid of Wi-Fi
 * @param[in]   password    password of Wi-Fi
 *
 * @return
 *      - ESP_OK on success
 *      - others on failure
 */
esp_err_t esp_ot_wifi_connect(const char *ssid, const char *password);

/**
 * @brief This function disconnects Wi-Fi.
 *
 * @return
 *      - ESP_OK on success
 *      - others on failure
 */
esp_err_t esp_ot_wifi_disconnect(void);

/**
 * @brief Scan for nearby Wi-Fi access points (station mode).
 *
 * Brings the Wi-Fi station up the same way esp_ot_wifi_connect() does (so a subsequent connect reuses
 * the already-initialized stack, with no re-init), runs a blocking active scan, and copies up to
 * @p max results into @p out_records. Intended to back an on-device provisioning UI.
 *
 * @param[out]  out_records  caller-provided buffer for scan results
 * @param[in]   max          capacity of @p out_records
 * @param[out]  out_count    number of records written
 *
 * @return
 *      - ESP_OK on success
 *      - others on failure
 */
esp_err_t esp_ot_wifi_scan(wifi_ap_record_t *out_records, uint16_t max, uint16_t *out_count);

/**
 * @brief Hand Wi-Fi credentials from an on-device provisioning UI to a waiter.
 *
 * Stores the credentials and unblocks a pending esp_ot_wifi_provision_wait(). Requires
 * esp_ot_wifi_config_init() to have been called.
 *
 * @param[in]   ssid      SSID to connect to
 * @param[in]   password  password (may be NULL/empty for open networks)
 *
 * @return
 *      - ESP_OK on success
 *      - others on failure
 */
esp_err_t esp_ot_wifi_provision_submit(const char *ssid, const char *password);

/**
 * @brief Block until credentials are submitted via esp_ot_wifi_provision_submit().
 *
 * @param[out]  ssid        buffer to receive the SSID
 * @param[in]   ssid_len    size of @p ssid
 * @param[out]  password    buffer to receive the password
 * @param[in]   pw_len      size of @p password
 * @param[in]   timeout_ms  milliseconds to wait, or 0 to wait forever
 *
 * @return
 *      - ESP_OK on success
 *      - ESP_ERR_TIMEOUT if no credentials were submitted within the timeout
 *      - others on failure
 */
esp_err_t esp_ot_wifi_provision_wait(char *ssid, size_t ssid_len, char *password, size_t pw_len, uint32_t timeout_ms);

/**
 * @brief Start a persistent task that connects whenever credentials are submitted via
 *        esp_ot_wifi_provision_submit(). Unlike a one-shot wait, this keeps handling submissions for
 *        the lifetime of the device, so the UI can change the Wi-Fi network at runtime (not just at
 *        first setup). If a network is already connected, it is dropped first for a clean switch.
 *        Idempotent (only the first call creates the task).
 */
void esp_ot_wifi_provision_run_task(void);

/**
 * @brief This function initializes the nvs for Wi-Fi configurations.
 *
 * @return
 *      - ESP_OK on success
 *      - others on failure
 */
esp_err_t esp_ot_wifi_config_init(void);

/**
 * @brief This function sets the Wi-Fi ssid.
 *
 * @param[in]   ssid    pointer to ssid of Wi-Fi
 *
 * @return
 *      - ESP_OK on success
 *      - others on failure
 */
esp_err_t esp_ot_wifi_config_set_ssid(const char *ssid);

/**
 * @brief This function gets the Wi-Fi ssid.
 *
 * @param[in]   password    pointer to password of Wi-Fi
 *
 * @return
 *      - ESP_OK on success
 *      - others on failure
 */
esp_err_t esp_ot_wifi_config_get_ssid(char *ssid);

/**
 * @brief This function sets the Wi-Fi password.
 *
 * @param[in]   ssid    pointer to ssid of Wi-Fi
 *
 * @return
 *      - ESP_OK on success
 *      - others on failure
 */
esp_err_t esp_ot_wifi_config_set_password(const char *password);

/**
 * @brief This function gets the Wi-Fi password.
 *
 * @param[in]   password    pointer to password of Wi-Fi
 *
 * @return
 *      - ESP_OK on success
 *      - others on failure
 */
esp_err_t esp_ot_wifi_config_get_password(char *password);

/**
 * @brief This function clears the Wi-Fi configurations stored in nvs.
 *
 * @return
 *      - ESP_OK on success
 *      - others on failure
 */
esp_err_t esp_ot_wifi_config_clear(void);

/**
 * @brief This function gets the Wi-Fi state.
 *
 * @return
 *      OT_WIFI_DISCONNECTED if Wi-Fi is disconnected
 *      OT_WIFI_CONNECTED if Wi-Fi is connected
 *      OT_WIFI_RECONNECTING if Wi-Fi is reconnecting
 */
esp_ot_wifi_state_t esp_ot_wifi_state_get(void);

#ifdef __cplusplus
}
#endif
