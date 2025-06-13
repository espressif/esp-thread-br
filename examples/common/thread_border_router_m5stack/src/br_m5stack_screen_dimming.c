/*
 * SPDX-FileCopyrightText: 2025 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: CC0-1.0
 *
 */

#include "br_m5stack_screen_dimming.h"

#include "esp_log.h"
#include "esp_timer.h"
#include "lvgl.h"
#include "bsp/esp-bsp.h"

#define FULL_BRIGHTNESS 100

static esp_timer_handle_t inactivity_timer = NULL;
static bool screen_dimmed = false;

static const char *TAG = "ScreenDimming";

static void reset_inactivity_timer(void)
{
    if (inactivity_timer) {
        esp_timer_stop(inactivity_timer);
        esp_timer_start_once(inactivity_timer, CONFIG_OPENTHREAD_INACTIVE_SCREEN_TIMEOUT * 1000000);
    }
}

static void inactivity_timer_callback(void *arg)
{
    if (!screen_dimmed) {
        ESP_LOGI(TAG, "No touch detected for %d seconds. Dimming screen.", CONFIG_OPENTHREAD_INACTIVE_SCREEN_TIMEOUT);
        bsp_display_brightness_set(CONFIG_OPENTHREAD_DIMMED_BRIGHTNESS);
        screen_dimmed = true;
    }
}

static void create_inactivity_timer(void)
{
    const esp_timer_create_args_t timer_args = {.callback = inactivity_timer_callback, .name = "inactivity_timer"};

    ESP_ERROR_CHECK(esp_timer_create(&timer_args, &inactivity_timer));
}

static void touch_event_handler(lv_event_t *e)
{
    if (e->code == LV_EVENT_PRESSED || e->code == LV_EVENT_RELEASED) {
        if (screen_dimmed) {
            ESP_LOGI(TAG, "Touch detected. Restoring full brightness.");
            bsp_display_brightness_set(FULL_BRIGHTNESS);
            screen_dimmed = false;
        }

        reset_inactivity_timer();
    }
}

void setup_inactivity_monitor(void)
{
    create_inactivity_timer();

    esp_timer_start_once(inactivity_timer, CONFIG_OPENTHREAD_INACTIVE_SCREEN_TIMEOUT);
}

void add_touch_event_handler(lv_obj_t *obj)
{
    lv_obj_add_event_cb(obj, touch_event_handler, LV_EVENT_PRESSED, NULL);
    lv_obj_add_event_cb(obj, touch_event_handler, LV_EVENT_RELEASED, NULL);
}
