/*
 * SPDX-FileCopyrightText: 2025 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: CC0-1.0
 *
 */

#include "br_m5stack_common.h"
#if CONFIG_OPENTHREAD_DIM_INACTIVE_SCREEN
#include "br_m5stack_screen_dimming.h"
#endif

#include "esp_check.h"
#include "esp_err.h"
#include "esp_log.h"
#include "lvgl.h"
#include "bsp/esp-bsp.h"
#include "core/lv_obj_tree.h"

typedef struct {
    lv_obj_t *ta;
    void *user_data;
} br_m5stack_kb_context_t;

static br_m5stack_kb_callback_t br_m5stack_kb_callback = NULL;
static br_m5stack_kb_context_t kb_context;
static lv_obj_t *s_base_page = NULL;
static lv_obj_t *s_warning_page = NULL;
#if CONFIG_OPENTHREAD_BATTERY_LEVEL
static lv_obj_t *s_battery_label = NULL;
#endif

void br_m5stack_delete_page_from_button(lv_event_t *e)
{
    esp_err_t ret = ESP_OK;
    (void)ret;
    lv_obj_t *btn = NULL;
    lv_obj_t *page = NULL;

    btn = lv_event_get_target(e);
    ESP_GOTO_ON_FALSE(btn, ESP_FAIL, exit, BR_M5STACK_TAG, "Failed to get the target button for deleting");
    page = lv_obj_get_parent(btn);
    ESP_GOTO_ON_FALSE(page, ESP_FAIL, exit, BR_M5STACK_TAG, "Failed to get the parent page of button for deleting");

    lv_obj_del(page);
    btn = NULL;

exit:
    BR_M5STACK_DELETE_OBJ_IF_EXIST(btn);
}

void br_m5stack_hidden_page_from_button(lv_event_t *e)
{
    esp_err_t ret = ESP_OK;
    (void)ret;
    lv_obj_t *btn = NULL;
    lv_obj_t *page = NULL;

    btn = lv_event_get_target(e);
    ESP_GOTO_ON_FALSE(btn, ESP_FAIL, exit, BR_M5STACK_TAG, "Failed to get the target button for hiding");
    page = lv_obj_get_parent(btn);
    ESP_GOTO_ON_FALSE(page, ESP_FAIL, exit, BR_M5STACK_TAG, "Failed to get the parent page of button for hiding");

    br_m5stack_hidden_page(page);
    btn = NULL;

exit:
    BR_M5STACK_DELETE_OBJ_IF_EXIST(btn);
}

void br_m5stack_display_page_from_button(lv_event_t *e)
{
    lv_obj_t *page = lv_event_get_user_data(e);
    ESP_RETURN_ON_FALSE(page, , BR_M5STACK_TAG, "Failed to get the page for display");
    br_m5stack_display_page(page);
}

#if CONFIG_OPENTHREAD_BATTERY_LEVEL
static uint8_t get_battery_charging_state(void)
{
    uint8_t reg = 0x01; // AXP2101 power mode register
    uint8_t data[1] = {0};

    ESP_RETURN_ON_ERROR(
        i2c_master_write_to_device(BSP_I2C_NUM, BSP_AXP2101_ADDR, &reg, sizeof(reg), 1000 / portTICK_PERIOD_MS),
        BR_M5STACK_TAG, "I2C write failed");
    ESP_RETURN_ON_ERROR(
        i2c_master_read_from_device(BSP_I2C_NUM, BSP_AXP2101_ADDR, data, sizeof(data), 1000 / portTICK_PERIOD_MS),
        BR_M5STACK_TAG, "I2C read failed");

    uint8_t chg_status = data[0] & 0x07;

    if (chg_status == 0x04) {
        return 3; // Charge completed
    } else {
        // Bits 6:5 represent charging status
        return (data[0] >> 5) & 0x03;
    }
}

static uint8_t get_battery_percentage(void)
{
    uint8_t reg = 0xA4;
    uint8_t data[1] = {0};

    ESP_RETURN_ON_ERROR(
        i2c_master_write_to_device(BSP_I2C_NUM, BSP_AXP2101_ADDR, &reg, sizeof(reg), 1000 / portTICK_PERIOD_MS),
        BR_M5STACK_TAG, "I2C write failed");
    ESP_RETURN_ON_ERROR(
        i2c_master_read_from_device(BSP_I2C_NUM, BSP_AXP2101_ADDR, data, sizeof(data), 1000 / portTICK_PERIOD_MS),
        BR_M5STACK_TAG, "I2C read failed");

    return data[0];
}

static uint16_t get_axp2101_vbat_millivolts(void)
{
    uint8_t reg = 0x34;
    uint8_t data[2] = {0};

    ESP_RETURN_ON_ERROR(
        i2c_master_write_to_device(BSP_I2C_NUM, BSP_AXP2101_ADDR, &reg, sizeof(reg), 1000 / portTICK_PERIOD_MS),
        BR_M5STACK_TAG, "I2C write failed");
    ESP_RETURN_ON_ERROR(
        i2c_master_read_from_device(BSP_I2C_NUM, BSP_AXP2101_ADDR, data, sizeof(data), 1000 / portTICK_PERIOD_MS),
        BR_M5STACK_TAG, "I2C read failed");

    uint16_t raw = ((data[0] & 0x3F) << 8) | data[1];
    return raw;
}

uint8_t axp2101_vbat_percent_nonlinear_mv(uint16_t avg_mv, uint8_t charging_state)
{
    const vbat_table_t *table = (charging_state == 1) ? vbat_mv_table_charging : vbat_mv_table_discharging;

    size_t n = (charging_state == 1) ? sizeof(vbat_mv_table_charging) / sizeof(vbat_mv_table_charging[0])
                                     : sizeof(vbat_mv_table_discharging) / sizeof(vbat_mv_table_discharging[0]);

    if (avg_mv >= table[0].mv)
        return 100;
    if (avg_mv <= table[n - 1].mv)
        return 0;

    for (size_t i = 1; i < n; ++i) {
        if (avg_mv >= table[i].mv) {
            uint16_t mv_high = table[i - 1].mv;
            uint16_t mv_low = table[i].mv;
            uint8_t pct_high = table[i - 1].percent;
            uint8_t pct_low = table[i].percent;

            uint16_t mv_range = mv_high - mv_low;
            uint16_t mv_offset = avg_mv - mv_low;

            return pct_low + (uint8_t)(((uint32_t)(pct_high - pct_low) * mv_offset) / mv_range);
        }
    }

    return 0;
}

void br_m5stack_add_battery_level(lv_timer_t *timer)
{
    lv_obj_t *page = (lv_obj_t *)timer->user_data;

    uint8_t charging_state = get_battery_charging_state();
    uint16_t mv = get_axp2101_vbat_millivolts();

    // Get moving average of last 10 readings
    static uint16_t mv_history[AXP2101_AVG_COUNT] = {0};
    static size_t index = 0;
    static uint8_t last_charging_state = 0xFF;
    uint32_t sum = 0;
    uint16_t avg_mv;
    uint8_t percent;

    char buf[30];
    char batt_txt[64];
    lv_color_t batt_color;

    if (s_battery_label == NULL) {
        s_battery_label = br_m5stack_create_label(page, LV_SYMBOL_BATTERY_FULL, &lv_font_montserrat_10,
                                                  lv_color_black(), LV_ALIGN_TOP_MID, 0, 0);
        lv_obj_set_style_text_align(s_battery_label, LV_TEXT_ALIGN_CENTER, LV_PART_MAIN);
    }

    if (charging_state != last_charging_state) {
        for (size_t i = 0; i < AXP2101_AVG_COUNT; ++i) {
            mv_history[i] = mv;
        }
        index = 0;
        last_charging_state = charging_state;
    }

    mv_history[index] = mv;
    index = (index + 1) % AXP2101_AVG_COUNT;

    for (size_t i = 0; i < AXP2101_AVG_COUNT; ++i) {
        sum += mv_history[i];
    }

    avg_mv = (uint16_t)(sum / AXP2101_AVG_COUNT);
    percent = axp2101_vbat_percent_nonlinear_mv(avg_mv, charging_state);

    snprintf(buf, sizeof(buf), "%u%% ", percent);

    batt_color = (charging_state == 3) ? lv_color_make(0x00, 0x00, 0x7F) : // Done charging = blue
        (charging_state == 1)   ? lv_color_make(0x00, 0x6F, 0x00)          // Charging = green
        : (charging_state == 2) ? lv_color_make(0x9F, 0x6F, 0x00)          // Discharging = orange
                                : lv_color_make(0x9F, 0x00, 0x00);         // Not connected = red

    switch (charging_state) {
    case 3:                                           // Done charging
        batt_color = lv_color_make(0x00, 0x00, 0x7F); // Blue
        strcat(buf, LV_SYMBOL_BATTERY_FULL);
        break;
    case 1:                                           // Charging
        batt_color = lv_color_make(0x00, 0x6F, 0x00); // Green
        strcat(buf, LV_SYMBOL_CHARGE);
        break;
    case 2:                                           // Discharging
        batt_color = lv_color_make(0x9F, 0x6F, 0x00); // Orange
        if (percent > 90) {
            strcat(buf, LV_SYMBOL_BATTERY_FULL);
        } else if (percent > 70) {
            strcat(buf, LV_SYMBOL_BATTERY_3);
        } else if (percent > 30) {
            strcat(buf, LV_SYMBOL_BATTERY_2);
        } else if (percent > 10) {
            strcat(buf, LV_SYMBOL_BATTERY_1);
        } else {
            strcat(buf, LV_SYMBOL_BATTERY_EMPTY);
        }
        break;
    default:                                          // Not connected
        batt_color = lv_color_make(0x9F, 0x00, 0x00); // Red
        snprintf(buf, sizeof(buf), "%s%s", LV_SYMBOL_USB, " No batt.\nconnected");
        break;
    }

#if CONFIG_OPENTHREAD_BATTERY_VOLTAGE
    if (charging_state != 0) {
        snprintf(batt_txt, sizeof(batt_txt), "%s\n%u.%03uV\nreg: %u%%", buf, avg_mv / 1000, avg_mv % 1000,
                 get_battery_percentage());
    } else {
#endif
        strncpy(batt_txt, buf, sizeof(batt_txt));
#if CONFIG_OPENTHREAD_BATTERY_VOLTAGE
    }
#endif

    lv_label_set_text(s_battery_label, batt_txt);
    lv_obj_set_style_text_color(s_battery_label, batt_color, LV_STATE_DEFAULT);
}
#endif // CONFIG_OPENTHREAD_BATTERY_LEVEL

void br_m5stack_add_esp_tiny_logo(lv_obj_t *page)
{
    lv_obj_t *img_logo = NULL;
    lv_obj_t *img_text = NULL;

    LV_IMG_DECLARE(esp_logo_tiny);
    img_logo = lv_img_create(page);
    ESP_RETURN_ON_FALSE(img_logo, , BR_M5STACK_TAG, "Failed to create an image logo");
    lv_img_set_src(img_logo, &esp_logo_tiny);
    lv_obj_align(img_logo, LV_ALIGN_TOP_LEFT, 0, 0);
    img_text = lv_label_create(page);
    ESP_RETURN_ON_FALSE(img_text, , BR_M5STACK_TAG, "Failed to create an image text");
    lv_label_set_text(img_text, "Espressif");
    lv_obj_set_style_text_color(img_text, lv_color_black(), LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(img_text, &lv_font_montserrat_20, LV_PART_MAIN);
    lv_obj_align_to(img_text, img_logo, LV_ALIGN_OUT_RIGHT_MID, 5, 0);
}

void br_m5stack_create_base(void)
{
    s_base_page = lv_obj_create(lv_scr_act());
    assert(s_base_page);
    lv_obj_add_flag(s_base_page, LV_OBJ_FLAG_HIDDEN);
}

lv_obj_t *br_m5stack_create_button(lv_coord_t w, lv_coord_t h, lv_event_cb_t event_cb, lv_event_code_t filter,
                                   char *txt, void *user_data)
{
    esp_err_t ret = ESP_OK;
    lv_obj_t *btn = NULL;
    lv_obj_t *label = NULL;

    btn = lv_btn_create(s_base_page);
    ESP_GOTO_ON_FALSE(btn, ESP_FAIL, exit, BR_M5STACK_TAG, "Failed to create a button");
    lv_obj_set_style_bg_color(btn, lv_color_make(220, 220, 220), LV_STATE_DEFAULT);
    lv_obj_set_size(btn, w, h);

    if (event_cb) {
        lv_obj_add_event_cb(btn, event_cb, filter, user_data);
    }

    label = lv_label_create(btn);
    ESP_GOTO_ON_FALSE(label, ESP_FAIL, exit, BR_M5STACK_TAG, "Failed to create a lable for button");
    lv_label_set_text(label, txt);
    lv_obj_set_style_text_color(label, lv_color_black(), LV_STATE_DEFAULT);
    lv_obj_center(label);

    lv_label_set_long_mode(label, LV_LABEL_LONG_DOT);
    lv_obj_set_width(label, w - 10);
    lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);

#if CONFIG_OPENTHREAD_DIM_INACTIVE_SCREEN
    add_touch_event_handler(btn);
#endif

exit:
    if (ret != ESP_OK) {
        BR_M5STACK_DELETE_OBJ_IF_EXIST(btn);
    }
    return btn;
}

lv_obj_t *br_m5stack_create_label(lv_obj_t *parent, const char *txt, const lv_font_t *font, lv_color_t color,
                                  lv_align_t align, lv_coord_t x, lv_coord_t y)
{
    lv_obj_t *label = lv_label_create(parent);
    ESP_RETURN_ON_FALSE(label, NULL, BR_M5STACK_TAG, "Failed to create a label");
    lv_label_set_text(label, txt);
    lv_obj_set_style_text_color(label, color, LV_STATE_DEFAULT);
    lv_obj_set_style_text_font(label, font, LV_PART_MAIN);
    lv_obj_align(label, align, x, y);

#if CONFIG_OPENTHREAD_DIM_INACTIVE_SCREEN
    add_touch_event_handler(label);
#endif

    return label;
}

void br_m5stack_modify_label(lv_obj_t *obj, const char *txt)
{
    lv_label_set_text(obj, txt);
}

lv_obj_t *br_m5stack_create_blank_page(lv_obj_t *parent)
{
    lv_obj_t *new_page = lv_obj_create(parent);
    ESP_RETURN_ON_FALSE(new_page, NULL, BR_M5STACK_TAG, "Failed to create a blank page");
    lv_obj_set_size(new_page, LV_PCT(100), LV_PCT(100));
    lv_obj_set_style_bg_color(new_page, lv_obj_get_style_bg_color(parent, LV_STATE_DEFAULT), LV_STATE_DEFAULT);
    lv_obj_center(new_page);
    lv_obj_set_style_pad_all(new_page, 0, LV_PART_MAIN);

#if CONFIG_OPENTHREAD_DIM_INACTIVE_SCREEN
    add_touch_event_handler(new_page);
#endif

    return new_page;
}

void br_m5stack_add_btn_to_page(lv_obj_t *page, lv_obj_t *btn, lv_align_t align, lv_coord_t x, lv_coord_t y)
{
    lv_obj_set_parent(btn, page);
    lv_obj_align(btn, align, x, y);
}

static void kb_event_cb(lv_event_t *e)
{
    lv_obj_t *kb = lv_event_get_target(e);
    ESP_RETURN_ON_FALSE(kb, , BR_M5STACK_TAG, "Failed to handle keyboard event");
    br_m5stack_kb_context_t *context = (br_m5stack_kb_context_t *)lv_event_get_user_data(e);
    lv_obj_t *ta = context->ta;
    lv_obj_t *kb_base_page = lv_obj_get_parent(kb);

    lv_textarea_set_one_line(ta, true);

    if (e->code == LV_EVENT_READY) {
        char input_str[128];
        strcpy(input_str, lv_textarea_get_text(ta));
        lv_obj_del(kb_base_page);
        if (br_m5stack_kb_callback) {
            br_m5stack_kb_callback(input_str, context->user_data);
            br_m5stack_kb_callback = NULL;
        }
    } else if (e->code == LV_EVENT_CANCEL) {
        br_m5stack_kb_callback = NULL;
        lv_obj_del(kb_base_page);
    }
}

void br_m5stack_create_keyboard(lv_obj_t *page, br_m5stack_kb_callback_t callback, void *user_data, bool only_num)
{
    esp_err_t ret = ESP_OK;
    lv_obj_t *kb_base_page = NULL;
    lv_obj_t *ta = NULL;
    lv_obj_t *kb = NULL;

    kb_base_page = br_m5stack_create_blank_page(page);
    ESP_GOTO_ON_FALSE(kb_base_page, ESP_FAIL, exit, BR_M5STACK_TAG, "Failed to create a page for keyboard");
    ta = lv_textarea_create(kb_base_page);
    ESP_GOTO_ON_FALSE(ta, ESP_FAIL, exit, BR_M5STACK_TAG, "Failed to create a textbox");
    kb = lv_keyboard_create(kb_base_page);
    ESP_GOTO_ON_FALSE(kb, ESP_FAIL, exit, BR_M5STACK_TAG, "Failed to create a keyboard");

    lv_obj_set_size(ta, 280, 20);
    lv_obj_align(ta, LV_ALIGN_TOP_MID, 0, 15);
    if (only_num) {
        lv_keyboard_set_mode(kb, LV_KEYBOARD_MODE_NUMBER);
    }
    lv_obj_set_size(kb, LV_PCT(100), LV_PCT(70));
    lv_obj_align(kb, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_keyboard_set_textarea(kb, ta);

    kb_context.ta = ta;
    kb_context.user_data = user_data;
    lv_obj_add_event_cb(kb, kb_event_cb, LV_EVENT_VALUE_CHANGED, (void *)(&kb_context));
    lv_obj_add_event_cb(kb, kb_event_cb, LV_EVENT_READY, (void *)(&kb_context));
    lv_obj_add_event_cb(kb, kb_event_cb, LV_EVENT_CANCEL, (void *)(&kb_context));
    br_m5stack_kb_callback = callback;

exit:
    if (ret != ESP_OK) {
        BR_M5STACK_DELETE_OBJ_IF_EXIST(kb_base_page);
    }
}

static void warning_page_cb(lv_timer_t *timer)
{
    lv_obj_del(s_warning_page);
    s_warning_page = NULL;
    lv_timer_del(timer);
}

lv_obj_t *br_m5stack_create_warn(char *warning, uint32_t delay_ms)
{
    esp_err_t ret = ESP_OK;
    lv_obj_t *label = NULL;

    s_warning_page = br_m5stack_create_blank_page(lv_layer_top());
    ESP_GOTO_ON_FALSE(s_warning_page, ESP_FAIL, exit, BR_M5STACK_TAG, "Failed to create a warning page");
    label = br_m5stack_create_label(s_warning_page, warning, &lv_font_montserrat_20, lv_color_make(255, 0, 0),
                                    LV_ALIGN_CENTER, 0, 0);
    ESP_GOTO_ON_FALSE(label, ESP_FAIL, exit, BR_M5STACK_TAG, "Failed to create a label for warning page");

    if (delay_ms != 0) {
        lv_timer_create(warning_page_cb, delay_ms, NULL);
    }

#if CONFIG_OPENTHREAD_DIM_INACTIVE_SCREEN
    add_touch_event_handler(s_warning_page);
#endif

exit:
    if (ret != ESP_OK) {
        BR_M5STACK_DELETE_OBJ_IF_EXIST(s_warning_page);
    }
    return s_warning_page;
}

void br_m5stack_delete_page(lv_obj_t *page)
{
    lv_obj_del(page);
}

void br_m5stack_hidden_page(lv_obj_t *page)
{
    lv_obj_move_background(page);
    lv_obj_add_flag(page, LV_OBJ_FLAG_HIDDEN);
}

void br_m5stack_display_page(lv_obj_t *page)
{
    lv_obj_move_foreground(page);
    lv_obj_clear_flag(page, LV_OBJ_FLAG_HIDDEN);
}