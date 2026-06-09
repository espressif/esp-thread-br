/*
 * SPDX-FileCopyrightText: 2025 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: CC0-1.0
 *
 */

#pragma once

#include "lvgl.h"

#ifdef __cplusplus
extern "C" {
#endif

#define BR_M5TAB5_TAG "br_m5tab5"

typedef char br_m5tab5_err_msg_t[128];

#define BR_M5TAB5_GOTO_ON_FALSE(x, goto_tag, msg, ...)              \
    do {                                                            \
        if (!(x)) {                                                 \
            snprintf(err_msg, sizeof(err_msg), msg, ##__VA_ARGS__); \
            goto goto_tag;                                          \
        }                                                           \
    } while (0)

#define BR_M5TAB5_DELETE_OBJ_IF_EXIST(x) \
    do {                                 \
        if (x) {                         \
            lv_obj_delete(x);            \
            x = NULL;                    \
        }                                \
    } while (0)

#define BR_M5TAB5_CREATE_WARNING_IF_EXIST(timeout_ms)   \
    do {                                                \
        if (err_msg[0] != 0) {                          \
            br_m5tab5_create_warn(err_msg, timeout_ms); \
        }                                               \
    } while (0)

void br_m5tab5_delete_page_from_button(lv_event_t *e);

void br_m5tab5_create_base(void);

lv_obj_t *br_m5tab5_create_button(lv_coord_t w, lv_coord_t h, lv_event_cb_t event_cb, lv_event_code_t filter, char *txt,
                                  void *user_data);

lv_obj_t *br_m5tab5_create_label(lv_obj_t *parent, const char *txt, const lv_font_t *font, lv_color_t color,
                                 lv_align_t align, lv_coord_t x, lv_coord_t y);

lv_obj_t *br_m5tab5_create_blank_page(lv_obj_t *parent);

void br_m5tab5_add_btn_to_page(lv_obj_t *page, lv_obj_t *btn, lv_align_t align, lv_coord_t x, lv_coord_t y);

lv_obj_t *br_m5tab5_create_warn(char *warning, uint32_t delay_ms);

void br_m5tab5_delete_page(lv_obj_t *page);

void br_m5tab5_hidden_page(lv_obj_t *page);

void br_m5tab5_display_page(lv_obj_t *page);

lv_obj_t *br_m5tab5_create_factoryreset_button(lv_obj_t *page);

/* Open the factory-reset confirmation overlay (Yes/No, auto-cancel after 10 s). The `e` argument is
 * unused, so it can be passed NULL when invoked directly (not just as a button callback). */
void br_m5tab5_factoryreset_confirm(lv_event_t *e);

#ifdef __cplusplus
} /* extern "C" */
#endif
