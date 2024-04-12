/*
 * SPDX-FileCopyrightText: 2015-2022 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Unlicense OR CC0-1.0
 */

#include <sys/time.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/semphr.h"
#include "esp_log.h"
#include "esp_check.h"
#include "bsp/esp-bsp.h"
#include "lvgl.h"
#include "ui_boot_animate.h"

// static const char *TAG = "ui_for";
bool flag_ui_ready = false;

static void ui_after_boot(void)
{
    lv_obj_t *border_router = lv_label_create(lv_scr_act());         /*Add a label to the button*/
    lv_label_set_text(border_router, "Thread Border Router"); /*Set the labels text*/
    lv_obj_set_style_text_color(border_router, lv_color_black(), LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(border_router, &lv_font_montserrat_26, LV_PART_MAIN);
    lv_obj_center(border_router);


    lv_obj_t *booting = lv_label_create(lv_scr_act());         /*Add a label to the button*/
    lv_label_set_text(booting, "booting..."); /*Set the labels text*/
    lv_obj_set_style_text_color(booting, lv_color_black(), LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(booting, &lv_font_montserrat_16, LV_PART_MAIN);
    lv_obj_align_to(booting, border_router, LV_ALIGN_OUT_BOTTOM_MID, 0, 20);
    flag_ui_ready = true;
}


esp_err_t ui_for_br_start(void)
{
    bsp_i2c_init();
    bsp_display_start();
    bsp_display_lock(0);
    bsp_display_backlight_on();
    lv_obj_set_style_bg_color(lv_scr_act(), lv_color_make(237, 238, 239), LV_STATE_DEFAULT);
    boot_animate_start(ui_after_boot);

    bsp_display_unlock();
    

    return ESP_OK;
}
