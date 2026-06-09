/*
 * SPDX-FileCopyrightText: 2025 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: CC0-1.0
 *
 */

#include "br_m5tab5_animation.h"
#include "assert.h"
#include "br_m5tab5_theme.h"

#include "lvgl.h"
#include "bsp/esp-bsp.h"

#include <math.h>

#ifndef PI
#define PI (3.14159f)
#endif

static lv_obj_t *arc[3];
static void (*g_boot_anim_end_cb)(void) = NULL;

static void anim_timer_cb(lv_timer_t *timer)
{
    static int32_t count = -90;
    lv_obj_t *page = (lv_obj_t *)lv_timer_get_user_data(timer);

    /* Spinning-arc boot animation. (The ESP logo/text bitmaps were dropped in the LVGL 9
     * port — their LVGL 8 TRUE_COLOR_ALPHA data is not compatible with LVGL 9 image formats.) */
    if (count < 90) {
        lv_coord_t arc_start = count > 0 ? (1 - cosf(count / 180.0f * PI)) * 270 : 0;
        lv_coord_t arc_len = (sinf(count / 180.0f * PI) + 1) * 135;

        for (size_t i = 0; i < sizeof(arc) / sizeof(arc[0]); i++) {
            lv_arc_set_bg_angles(arc[i], arc_start, arc_len);
            lv_arc_set_rotation(arc[i], (count + 120 * (i + 1)) % 360);
        }
    }

    if (count == 90) {
        for (size_t i = 0; i < sizeof(arc) / sizeof(arc[0]); i++) {
            lv_obj_delete(arc[i]);
        }
    }

    if ((count += 2) >= 92) {
        lv_timer_delete(timer);
        lv_obj_delete(page);

        if (g_boot_anim_end_cb) {
            g_boot_anim_end_cb();
        }
    }
}

void boot_animation_start(void (*fn)(void))
{
    g_boot_anim_end_cb = fn;

    bsp_display_lock(0);
    lv_obj_t *page = lv_obj_create(lv_screen_active());
    assert(page);
    /* Fill the screen with a percentage size (not fixed pixels) so the page -- and the centered arcs --
     * re-fit when IMU auto-rotation flips the display to landscape mid-animation. */
    lv_obj_set_size(page, LV_PCT(100), LV_PCT(100));
    lv_obj_center(page);
    lv_obj_clear_flag(page, LV_OBJ_FLAG_SCROLLABLE);
    br_m5tab5_theme_apply_page(page, true); /* dark splash to match the rest of the UI */

    const lv_color_t arc_color[] = {
        lv_color_hex(0x2DD4BF), /* accent teal */
        lv_color_hex(0x1C8C82), /* dimmer       */
        lv_color_hex(0x12554F), /* dimmest      */
    };
    for (size_t i = 0; i < sizeof(arc) / sizeof(arc[0]); i++) {
        arc[i] = lv_arc_create(page);
        lv_obj_clear_flag(arc[i], LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_size(arc[i], 520 - 70 * i, 520 - 70 * i);
        lv_arc_set_bg_angles(arc[i], 120 * i, 0 + 120 * i);
        lv_arc_set_value(arc[i], 0);
        lv_obj_remove_style(arc[i], NULL, LV_PART_KNOB);
        lv_obj_set_style_arc_width(arc[i], 22, 0);
        lv_obj_set_style_arc_color(arc[i], arc_color[i], 0);
        lv_obj_center(arc[i]);
    }

    lv_timer_create(anim_timer_cb, 20, page);
    bsp_display_unlock();
}