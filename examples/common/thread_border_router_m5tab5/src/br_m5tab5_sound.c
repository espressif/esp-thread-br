/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: CC0-1.0
 *
 */

#include "br_m5tab5_sound.h"
#include "br_m5tab5_common.h"

#include "esp_codec_dev.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "bsp/audio.h"
#include "bsp/esp-bsp.h"

#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

#include <math.h>
#include <stdlib.h>

#define SND_SR 48000
#define SND_MS 170
#define SND_SAMPLES (SND_SR * SND_MS / 1000)
#define SND_AMPLITUDE 0.50f /* half-scale: clearly audible with headroom (soft envelope limits inrush) */
#define SND_VOLUME 70       /* codec out volume (0-100); dial down once brownout behaviour is confirmed */
#define SND_PI 3.14159265f
#define SND_AMP_SETTLE_MS 30 /* NS4150B needs time to leave shutdown before audio, or the tone is lost  */
#define SND_AMP_TAIL_MS 30   /* keep the amp on until the I2S DMA tail has drained                      */

/* Power-on chord (the "startup chime"): a C-major chord swelled in and out over ~1.2 s, played during
 * the boot animation. Rendered into one buffer and written in a single call so the I2S DMA never
 * underruns mid-chord (chunked writes click between chunks on the small DMA buffer). */
#define CHORD_MS 1200
/* Loudness matching: a 4-note chord has a much higher crest factor than a single sine, so normalising
 * its *peak* leaves the average (perceived) level far below a single tone. Match RMS instead -- with a
 * hard peak ceiling so the higher target can't clip. CHORD_TARGET_RMS ~ the connect tone's RMS
 * (SND_AMPLITUDE / sqrt(2) ~= 0.35). */
#define CHORD_TARGET_RMS 0.33f
#define CHORD_PEAK_MAX 0.92f

static esp_codec_dev_handle_t s_codec = NULL;
static bool s_ok = false;
static QueueHandle_t s_queue = NULL;

static float tone_freq(br_tone_t t)
{
    switch (t) {
    case BR_TONE_CONNECT:
        return 880.0f;
    case BR_TONE_ERROR:
        return 330.0f;
    case BR_TONE_DEVICE:
        return 1047.0f;
    default:
        return 660.0f; /* boot */
    }
}

/* Power the amp, write a PCM buffer, then turn the amp back off so it draws no idle current. The amp
 * (NS4150B) is enabled only for the duration of playback. */
static void amp_on(void)
{
    bsp_feature_enable(BSP_FEATURE_SPEAKER, true);
    vTaskDelay(pdMS_TO_TICKS(SND_AMP_SETTLE_MS));
}

static void amp_off(void)
{
    vTaskDelay(pdMS_TO_TICKS(SND_AMP_TAIL_MS));
    bsp_feature_enable(BSP_FEATURE_SPEAKER, false);
}

static void play_tone(br_tone_t t)
{
    int16_t *buf = malloc(SND_SAMPLES * sizeof(int16_t));
    if (!buf) {
        return;
    }
    const float f = tone_freq(t);
    const float atk = 0.08f; /* attack fraction  */
    const float rel = 0.30f; /* release fraction */
    for (int i = 0; i < SND_SAMPLES; i++) {
        float ph = (float)i / SND_SAMPLES;
        float env = 1.0f;
        if (ph < atk) {
            env = ph / atk;
        } else if (ph > 1.0f - rel) {
            env = (1.0f - ph) / rel;
        }
        buf[i] = (int16_t)(SND_AMPLITUDE * env * 32767.0f * sinf(2.0f * SND_PI * f * (float)i / SND_SR));
    }

    ESP_LOGI(BR_M5TAB5_TAG, "Playing tone %d (%.0f Hz)", (int)t, f);
    amp_on();
    esp_codec_dev_write(s_codec, buf, SND_SAMPLES * sizeof(int16_t));
    amp_off();

    free(buf);
}

/* Sine lookup table (power-of-two size for a cheap masked index). Synthesising the ~1.2 s chord with
 * sinf() per sample was ~460k sinf calls, which -- at the sound task's low priority during boot -- got
 * starved by the LVGL animation and Wi-Fi bring-up and took seconds of wall-clock. Table lookups make
 * it a few ms, so the chord lands during the boot animation. */
#define SIN_TBL_SIZE 1024
static float s_sin_tbl[SIN_TBL_SIZE];
static bool s_sin_tbl_ready = false;

static void ensure_sin_table(void)
{
    if (s_sin_tbl_ready) {
        return;
    }
    for (int i = 0; i < SIN_TBL_SIZE; i++) {
        s_sin_tbl[i] = sinf(2.0f * SND_PI * (float)i / SIN_TBL_SIZE);
    }
    s_sin_tbl_ready = true;
}

/* Sample value (pre-normalisation): the swell envelope times the summed chord voices. inc[k] is each
 * voice's phase step in table entries per sample (note_hz * SIN_TBL_SIZE / sample_rate). */
static inline float chord_value(int i, int total, const float *inc, int n)
{
    const float atk = 0.12f; /* gentle swell-in */
    const float rel = 0.45f; /* long fade-out   */
    float ph = (float)i / total;
    float env = (ph < atk) ? ph / atk : (ph > 1.0f - rel ? (1.0f - ph) / rel : 1.0f);
    float s = 0.0f;
    for (int k = 0; k < n; k++) {
        uint32_t idx = (uint32_t)(inc[k] * (float)i) & (SIN_TBL_SIZE - 1);
        s += s_sin_tbl[idx];
    }
    return env * s;
}

/* The startup chord: a C-major chord (C4-E4-G4-C5) swelled in and out. Rendered fully into one buffer
 * (in PSRAM -- ~115 kB) and written once, so playback is gap-free. Peak-normalised so the chord is as
 * loud as a single tone (dividing by the voice count, as before, left it ~half as loud). */
static void play_startup(void)
{
    static const float notes[] = {261.63f, 329.63f, 392.00f, 523.25f};
    const int n = (int)(sizeof(notes) / sizeof(notes[0]));
    const int total = SND_SR * CHORD_MS / 1000;
    int16_t *buf = heap_caps_malloc(total * sizeof(int16_t), MALLOC_CAP_SPIRAM);
    if (!buf) {
        buf = malloc(total * sizeof(int16_t)); /* fall back to internal RAM */
    }
    if (!buf) {
        return;
    }

    ensure_sin_table();
    float inc[4];
    for (int k = 0; k < n; k++) {
        inc[k] = notes[k] * (float)SIN_TBL_SIZE / SND_SR; /* table entries advanced per sample */
    }

    /* Pass 1: measure RMS (for loudness) and peak (for the clip ceiling). Scale to the RMS target,
     * but never let the peak exceed CHORD_PEAK_MAX -- whichever limit binds first. */
    float peak = 0.0f;
    double sumsq = 0.0;
    for (int i = 0; i < total; i++) {
        float v = chord_value(i, total, inc, n);
        float a = fabsf(v);
        if (a > peak) {
            peak = a;
        }
        sumsq += (double)v * v;
    }
    float rms = (float)sqrt(sumsq / total);
    if (rms < 0.001f) {
        rms = 1.0f;
    }
    if (peak < 0.001f) {
        peak = 1.0f;
    }
    float scale_rms = CHORD_TARGET_RMS * 32767.0f / rms;
    float scale_peak = CHORD_PEAK_MAX * 32767.0f / peak;
    const float scale = scale_rms < scale_peak ? scale_rms : scale_peak;

    /* Pass 2: render the normalised chord. */
    for (int i = 0; i < total; i++) {
        buf[i] = (int16_t)(chord_value(i, total, inc, n) * scale);
    }

    ESP_LOGI(BR_M5TAB5_TAG, "Playing startup chord");
    amp_on();
    esp_codec_dev_write(s_codec, buf, total * sizeof(int16_t));
    amp_off();

    free(buf);
}

static void sound_task(void *arg)
{
    (void)arg;
    /* Startup chord during the boot animation. A brief pre-delay clears the display panel power-on
     * (which finishes before this task runs) without pushing the chord past the animation; the soft
     * envelope limits inrush. */
    vTaskDelay(pdMS_TO_TICKS(150));
    if (s_ok) {
        play_startup();
    }
    br_tone_t t;
    for (;;) {
        if (xQueueReceive(s_queue, &t, portMAX_DELAY) == pdTRUE && s_ok) {
            play_tone(t);
        }
    }
}

void br_m5tab5_sound_init(void)
{
    s_codec = bsp_audio_codec_speaker_init();
    if (!s_codec) {
        ESP_LOGW(BR_M5TAB5_TAG, "Audio unavailable; UI sounds disabled");
        return;
    }
    esp_codec_dev_sample_info_t fs = {
        .bits_per_sample = 16,
        .channel = 1,
        .sample_rate = SND_SR,
    };
    if (esp_codec_dev_open(s_codec, &fs) != 0) {
        ESP_LOGW(BR_M5TAB5_TAG, "Codec open failed; UI sounds disabled");
        return;
    }
    esp_codec_dev_set_out_vol(s_codec, SND_VOLUME);

    s_queue = xQueueCreate(4, sizeof(br_tone_t));
    if (!s_queue) {
        return;
    }
    s_ok = true; /* set before the task starts so its initial power-on chime can play */
    if (xTaskCreate(sound_task, "br_sound", 4096, NULL, 4, NULL) != pdPASS) {
        s_ok = false;
        vQueueDelete(s_queue);
        s_queue = NULL;
        return;
    }
    ESP_LOGI(BR_M5TAB5_TAG, "UI audio ready");
}

void br_m5tab5_sound_play(br_tone_t tone)
{
    if (!s_ok || !s_queue) {
        return;
    }
    xQueueSend(s_queue, &tone, 0); /* non-blocking; drop if the queue is full */
}
