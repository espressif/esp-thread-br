/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: CC0-1.0
 *
 * "Add a device" screen: shows a Thread commissioning ephemeral key as a QR + human code for the
 * user's Matter / smart-home app. (Historically the ePSKc "Share Thread Network Credential" page.)
 */

#include "br_m5tab5_epskc_page.h"
#include "br_m5tab5_common.h"
#include "br_m5tab5_layout.h"
#include "br_m5tab5_screen_dimming.h"
#include "br_m5tab5_theme.h"

#include <stdatomic.h>
#include <stdio.h>
#include <string.h>

#include "esp_check.h"
#include "esp_err.h"
#include "esp_log.h"
#include "esp_openthread.h"
#include "esp_openthread_lock.h"
#include "esp_openthread_netif_glue.h"
#include "esp_ot_wifi_cmd.h"
#include "lvgl.h"
#include "qrcode.h"
#include "bsp/esp-bsp.h"
#include "openthread/border_agent.h"
#include "openthread/border_routing.h"
#include "openthread/thread.h"
#include "openthread/verhoeff_checksum.h"

static _Atomic(lv_obj_t *) s_add_page; /* the overlay page; atomic so the OT event can close it */
static bool s_handler_registered = false;

/* ---- QR rendering (RGB565 into PSRAM) ---- */
static lv_image_dsc_t s_qrcode_img_dsc;
static int s_qrcode_scale = 3;

static void qrcode_display_func(esp_qrcode_handle_t qrcode)
{
    int qr_size = esp_qrcode_get_size(qrcode);
    int scale = s_qrcode_scale;
    int img_w = qr_size * scale;
    int img_h = qr_size * scale;

    if (s_qrcode_img_dsc.data) {
        heap_caps_free((void *)s_qrcode_img_dsc.data);
        s_qrcode_img_dsc.data = NULL;
    }

    size_t buf_size = (size_t)img_w * img_h * 2;
    uint16_t *buf = (uint16_t *)heap_caps_calloc(1, buf_size, MALLOC_CAP_SPIRAM);
    if (!buf) {
        ESP_LOGE(BR_M5TAB5_TAG, "Failed to allocate QR buffer");
        return;
    }
    memset(buf, 0xFF, buf_size); /* white */

    for (int y = 0; y < qr_size; y++) {
        for (int x = 0; x < qr_size; x++) {
            if (esp_qrcode_get_module(qrcode, x, y)) {
                for (int sy = 0; sy < scale; sy++) {
                    for (int sx = 0; sx < scale; sx++) {
                        buf[(y * scale + sy) * img_w + (x * scale + sx)] = 0x0000; /* black */
                    }
                }
            }
        }
    }

    s_qrcode_img_dsc.header.w = img_w;
    s_qrcode_img_dsc.header.h = img_h;
    s_qrcode_img_dsc.header.cf = LV_COLOR_FORMAT_RGB565;
    s_qrcode_img_dsc.header.stride = img_w * 2;
    s_qrcode_img_dsc.data_size = buf_size;
    s_qrcode_img_dsc.data = (const uint8_t *)buf;
}

static lv_obj_t *create_qrcode_image(lv_obj_t *parent, const char *text, int scale)
{
    memset(&s_qrcode_img_dsc, 0, sizeof(lv_image_dsc_t));
    s_qrcode_img_dsc.header.cf = LV_COLOR_FORMAT_RGB565;
    s_qrcode_scale = scale;

    esp_qrcode_config_t cfg = ESP_QRCODE_CONFIG_DEFAULT();
    cfg.max_qrcode_version = 5;
    cfg.qrcode_ecc_level = ESP_QRCODE_ECC_LOW;
    cfg.display_func = qrcode_display_func;
    ESP_RETURN_ON_FALSE(esp_qrcode_generate(&cfg, text) == ESP_OK, NULL, BR_M5TAB5_TAG, "Failed to generate QR");

    lv_obj_t *img = lv_image_create(parent);
    ESP_RETURN_ON_FALSE(img != NULL, NULL, BR_M5TAB5_TAG, "Failed to create QR image");
    lv_image_set_src(img, &s_qrcode_img_dsc);
    return img;
}

static bool generate_ephemeral_key(char *key_buf, bool random)
{
    char checksum;
    if (random) {
        for (size_t i = 0; i < 8; ++i) {
            key_buf[i] = (char)('0' + (esp_random() % 10));
        }
        key_buf[8] = '\0';
    } else if (strlen(key_buf) != 8) {
        return false;
    }
    bool ok = (otVerhoeffChecksumCalculate(key_buf, &checksum) == OT_ERROR_NONE);
    key_buf[8] = checksum;
    key_buf[9] = '\0';
    return ok;
}

/* ---- screen lifecycle ---- */
static void close_add_page(void *user_data)
{
    lv_obj_t *page = (lv_obj_t *)user_data;
    if (page) {
        br_m5tab5_delete_page(page);
    }
    br_m5tab5_show_main_page();
}

/* Fired by OpenThread when the ephemeral key is removed (commissioning done / expired). */
static void meshcop_remove_handler(void *args, esp_event_base_t base, int32_t event_id, void *data)
{
    (void)args;
    (void)base;
    (void)event_id;
    (void)data;
    lv_obj_t *page = atomic_exchange(&s_add_page, NULL);
    if (page) {
        lv_async_call(close_add_page, (void *)page);
    }
}

static void add_device_back(lv_event_t *e)
{
    (void)e;
    lv_obj_t *page = atomic_exchange(&s_add_page, NULL);
    if (page) {
        esp_openthread_lock_acquire(portMAX_DELAY);
        otBorderAgentEphemeralKeyStop(esp_openthread_get_instance());
        esp_openthread_lock_release();
        close_add_page(page);
    }
}

void br_m5tab5_add_device_init(void)
{
    if (s_handler_registered) {
        return;
    }
    esp_openthread_lock_acquire(portMAX_DELAY);
    esp_openthread_register_meshcop_e_handler(meshcop_remove_handler, false);
    esp_openthread_lock_release();
    s_handler_registered = true;
}

void br_m5tab5_add_device_show(void)
{
    esp_err_t error = ESP_FAIL;
    br_m5tab5_err_msg_t err_msg = "";
    char key[10] = "";

    /* Preconditions (under the OT lock). */
    esp_openthread_lock_acquire(portMAX_DELAY);
    otInstance *inst = esp_openthread_get_instance();
    esp_ot_wifi_state_t wifi_state = esp_ot_wifi_state_get();
    BR_M5TAB5_GOTO_ON_FALSE(wifi_state == OT_WIFI_CONNECTED, precond_done, "Wi-Fi is not connected");
    otDeviceRole role = otThreadGetDeviceRole(inst);
    BR_M5TAB5_GOTO_ON_FALSE(role != OT_DEVICE_ROLE_DISABLED && role != OT_DEVICE_ROLE_DETACHED, precond_done,
                            (role == OT_DEVICE_ROLE_DETACHED) ? "Thread is connecting...\nPlease wait"
                                                              : "Thread is not connected");
    BR_M5TAB5_GOTO_ON_FALSE(otBorderRoutingGetState(inst) == OT_BORDER_ROUTING_STATE_RUNNING, precond_done,
                            "Border router is not running");
    error = ESP_OK;
precond_done:
    esp_openthread_lock_release();
    if (error != ESP_OK) {
        BR_M5TAB5_CREATE_WARNING_IF_EXIST(1500);
        return;
    }

    if (!generate_ephemeral_key(key, true)) {
        br_m5tab5_create_warn("Could not start pairing", 1500);
        return;
    }
    esp_openthread_lock_acquire(portMAX_DELAY);
    otError err = otBorderAgentEphemeralKeyStart(esp_openthread_get_instance(), key,
                                                 CONFIG_OPENTHREAD_EPHEMERALKEY_LIFE_TIME * 1000,
                                                 CONFIG_OPENTHREAD_EPHEMERALKEY_PORT);
    esp_openthread_lock_release();
    if (err != OT_ERROR_NONE) {
        br_m5tab5_create_warn("Could not start pairing", 1500);
        return;
    }

    /* Dark overlay: title, hint, QR (on a white card for scan contrast), human code, Done. */
    lv_obj_t *page = br_m5tab5_create_blank_page(lv_screen_active());
    if (!page) {
        return;
    }
    br_m5tab5_theme_apply_page(page, false);
    lv_obj_set_flex_flow(page, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(page, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_row(page, 12, LV_PART_MAIN);
    lv_obj_clear_flag(page, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *title = lv_label_create(page);
    lv_label_set_text(title, "Add a device");
    lv_obj_set_style_text_color(title, BR_THEME_TEXT, LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(title, &lv_font_montserrat_32, LV_PART_MAIN);
    add_touch_event_handler(title);

    lv_obj_t *hint = lv_label_create(page);
    lv_label_set_text(hint, "Scan in your Matter or smart-home app,\nor enter the code below");
    lv_obj_set_style_text_color(hint, BR_THEME_TEXT_DIM, LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(hint, &lv_font_montserrat_24, LV_PART_MAIN);
    lv_obj_set_style_text_align(hint, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
    add_touch_event_handler(hint);

    lv_obj_t *qrwrap = lv_obj_create(page);
    lv_obj_set_size(qrwrap, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_style_bg_color(qrwrap, lv_color_white(), LV_STATE_DEFAULT);
    lv_obj_set_style_bg_opa(qrwrap, LV_OPA_COVER, LV_STATE_DEFAULT);
    lv_obj_set_style_radius(qrwrap, 12, LV_PART_MAIN);
    lv_obj_set_style_border_width(qrwrap, 0, LV_PART_MAIN);
    lv_obj_set_style_pad_all(qrwrap, 14, LV_PART_MAIN); /* white quiet-zone around the QR */
    lv_obj_clear_flag(qrwrap, LV_OBJ_FLAG_SCROLLABLE);
    add_touch_event_handler(qrwrap);
    create_qrcode_image(qrwrap, key, 7);

    char code[14];
    snprintf(code, sizeof(code), "%.3s-%.3s-%.3s", key, key + 3, key + 6);
    lv_obj_t *codelbl = lv_label_create(page);
    lv_label_set_text(codelbl, code);
    lv_obj_set_style_text_color(codelbl, BR_THEME_ACCENT, LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(codelbl, &lv_font_montserrat_48, LV_PART_MAIN);
    add_touch_event_handler(codelbl);

    lv_obj_t *done = br_m5tab5_theme_button(page, "Done", BR_BTN_SECONDARY, add_device_back, NULL);
    if (done) {
        lv_obj_set_width(done, LV_PCT(50));
    }

    atomic_store(&s_add_page, page);
    br_m5tab5_display_page(page);
}
