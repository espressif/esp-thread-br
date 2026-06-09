/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: CC0-1.0
 *
 */

#include "br_m5tab5_autorotate.h"
#include "br_m5tab5_common.h"

#include "accel_gyro_bmi270.h"
#include "esp_err.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "lvgl.h"
#include "bsp/esp-bsp.h"

#include <stdlib.h>

static const char *TAG = "br_autorot";

/* Poll the accelerometer a few times a second; require a new orientation to persist for a few polls
 * before committing it (debounce, so it doesn't flicker while you move the device). */
#define POLL_PERIOD_US (300 * 1000)
#define STABLE_POLLS 3
/* Accel range is +-4g (set in accel_gyro_bmi270_enable_sensor), i.e. ~8192 LSB/g. Require the
 * dominant in-plane axis to be a clear, non-marginal tilt before rotating. */
#define MIN_TILT_LSB 4000 /* ~0.5 g */
#define DOMINANCE_NUM 5   /* dominant axis must exceed the other by 5/4 = 1.25x */
#define DOMINANCE_DEN 4

/* IMU liveness: at rest |accel| is always ~1 g (~8192 LSB at +-4g) and the largest single axis is
 * never below ~4700 LSB, so a sum-of-abs below this means the BMI270 returned no valid data -- usually
 * because it lost its config after a USB<->battery power glitch. Recover after a few such reads. */
#define IMU_DEAD_LSB 2000
#define IMU_DEAD_POLLS 3

static esp_timer_handle_t s_timer = NULL;
static lv_display_rotation_t s_current = LV_DISPLAY_ROTATION_0;
static lv_display_rotation_t s_candidate = LV_DISPLAY_ROTATION_0;
static int s_stable = 0;

/* Map the gravity vector to a display rotation.
 *
 * NOTE: the accel-axis -> rotation mapping below is a first guess; the BMI270's physical mounting on
 * the Tab5 determines the real axes/signs. Every committed rotation is logged with the raw accel, so
 * the mapping can be calibrated from a quick on-device test (hold the device in each orientation and
 * read the log). When the screen is roughly flat (Z dominant) the in-plane direction is ambiguous, so
 * the current rotation is kept. */
static lv_display_rotation_t orientation_from_accel(int16_t ax, int16_t ay, int16_t az)
{
    int axa = abs((int)ax);
    int aya = abs((int)ay);
    int aza = abs((int)az);

    /* Lying flat -> can't tell portrait from landscape; keep what we have. */
    if (aza >= axa && aza >= aya) {
        return s_current;
    }

    if (aya >= axa) {
        /* Y is the dominant in-plane axis -> portrait. */
        if (aya < MIN_TILT_LSB || aya * DOMINANCE_DEN < axa * DOMINANCE_NUM) {
            return s_current; /* not a clear enough tilt */
        }
        /* Calibrated on-device: natural portrait reads ay>0 and must render at rotation 0. */
        return (ay > 0) ? LV_DISPLAY_ROTATION_0 : LV_DISPLAY_ROTATION_180;
    } else {
        /* X is the dominant in-plane axis -> landscape. */
        if (axa < MIN_TILT_LSB || axa * DOMINANCE_DEN < aya * DOMINANCE_NUM) {
            return s_current;
        }
        return (ax > 0) ? LV_DISPLAY_ROTATION_90 : LV_DISPLAY_ROTATION_270;
    }
}

/* esp_timer context (not the LVGL task): safe to read the IMU over I2C and then take the display
 * lock to apply the rotation. */
static void poll_cb(void *arg)
{
    (void)arg;
    struct bmi2_sens_data data = {0};
    accel_gyro_bmi270_get_data(&data);

    /* Recover a de-configured / non-responding IMU (e.g. after a USB<->battery power-rail glitch). An
     * all-near-zero reading is physically impossible at rest, so treat several consecutive near-zero
     * reads as a dead sensor and re-init it (re-uploads the config) rather than rotating on garbage. */
    static int s_dead = 0;
    int mag = abs((int)data.acc.x) + abs((int)data.acc.y) + abs((int)data.acc.z);
    if (mag < IMU_DEAD_LSB) {
        if (++s_dead >= IMU_DEAD_POLLS) {
            s_dead = 0;
            ESP_LOGW(TAG, "IMU not responding (sum=%d); re-initializing", mag);
            if (accel_gyro_bmi270_reinit() == ESP_OK) {
                accel_gyro_bmi270_enable_sensor();
                ESP_LOGI(TAG, "IMU re-initialized");
            }
        }
        return;
    }
    s_dead = 0;

    lv_display_rotation_t want = orientation_from_accel(data.acc.x, data.acc.y, data.acc.z);
    if (want == s_current) {
        s_candidate = want;
        s_stable = 0;
        return;
    }

    if (want != s_candidate) {
        s_candidate = want;
        s_stable = 1;
        return;
    }
    if (++s_stable < STABLE_POLLS) {
        return;
    }

    /* Commit the new orientation. */
    s_stable = 0;
    s_current = want;
    ESP_LOGI(TAG, "rotate -> %d  (accel x=%d y=%d z=%d)", (int)want, data.acc.x, data.acc.y, data.acc.z);
    bsp_display_lock(portMAX_DELAY);
    lv_display_set_rotation(lv_display_get_default(), want);
    bsp_display_unlock();
}

void br_m5tab5_autorotate_start(void)
{
    if (accel_gyro_bmi270_init(bsp_i2c_get_handle()) != ESP_OK) {
        ESP_LOGW(TAG, "BMI270 init failed; auto-rotation disabled");
        return;
    }
    accel_gyro_bmi270_enable_sensor();

    const esp_timer_create_args_t args = {.callback = poll_cb, .name = "br_autorot"};
    if (esp_timer_create(&args, &s_timer) != ESP_OK) {
        ESP_LOGW(TAG, "failed to create auto-rotation timer");
        return;
    }
    esp_timer_start_periodic(s_timer, POLL_PERIOD_US);
    ESP_LOGI(TAG, "auto-rotation started (BMI270)");
}
