/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: CC0-1.0
 *
 */

#include "br_m5tab5_clock.h"
#include "br_m5tab5_common.h"

#include "esp_log.h"
#include "esp_netif_sntp.h"
#include "nvs.h"
#include "bsp/rtc.h"

#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include <time.h>

/* The RTC and the system clock are kept in UTC; the display timezone is applied only when formatting
 * local time (localtime_r picks up the TZ env var). Keeping the RTC in UTC means a timezone change is
 * purely a display change -- no RTC rewrite, and it stays correct across reboots. The POSIX TZ string
 * is persisted in NVS ("ui_config"/"tz") and re-applied at boot. */
#define BR_TZ_NVS_NS "ui_config"
#define BR_TZ_NVS_KEY "tz"

static bool s_valid = false;
static char s_tz[48] = "UTC0"; /* default: UTC, no DST */

/* Called by the SNTP task on each successful sync: mark time valid and persist UTC to the RTC so it
 * survives reboots (and is available offline). gmtime_r is timezone-independent, so the RTC holds UTC
 * regardless of the display timezone the user picked. */
static void on_sntp_sync(struct timeval *tv)
{
    s_valid = true;
    struct tm tmv;
    gmtime_r(&tv->tv_sec, &tmv);
    if (bsp_rtc_set_time(&tmv) == ESP_OK) {
        ESP_LOGI(BR_M5TAB5_TAG, "SNTP synced; RTC updated (UTC) to %04d-%02d-%02d %02d:%02d", tmv.tm_year + 1900,
                 tmv.tm_mon + 1, tmv.tm_mday, tmv.tm_hour, tmv.tm_min);
    }
}

/* Apply a POSIX TZ string to the C library so localtime_r() converts to local time. */
static void apply_tz(const char *posix_tz)
{
    setenv("TZ", posix_tz, 1);
    tzset();
}

void br_m5tab5_clock_init(void)
{
    /* Interpret the RTC as UTC during the seeding below, regardless of any prior TZ state. The user's
     * display timezone is applied afterwards. */
    apply_tz("UTC0");

    if (bsp_rtc_init() != ESP_OK) {
        ESP_LOGW(BR_M5TAB5_TAG, "RTC unavailable; clock stays blank until a time sync");
        s_valid = false;
        return;
    }

    struct tm tmv;
    esp_err_t err = bsp_rtc_get_time(&tmv);
    if (err == ESP_OK) {
        time_t epoch = mktime(&tmv); /* TZ defaults to UTC */
        if (epoch > 0) {
            struct timeval tv = {.tv_sec = epoch, .tv_usec = 0};
            settimeofday(&tv, NULL);
            s_valid = true;
            ESP_LOGI(BR_M5TAB5_TAG, "Clock seeded from RTC: %04d-%02d-%02d %02d:%02d", tmv.tm_year + 1900,
                     tmv.tm_mon + 1, tmv.tm_mday, tmv.tm_hour, tmv.tm_min);
        }
    } else {
        ESP_LOGW(BR_M5TAB5_TAG, "RTC time not set (power-loss); clock blank until sync");
        s_valid = false;
    }

    /* Apply the saved display timezone now that UTC seeding is done (RTC + system clock stay UTC). */
    nvs_handle_t h;
    if (nvs_open(BR_TZ_NVS_NS, NVS_READONLY, &h) == ESP_OK) {
        size_t len = sizeof(s_tz);
        nvs_get_str(h, BR_TZ_NVS_KEY, s_tz, &len); /* leaves the default if unset */
        nvs_close(h);
    }
    apply_tz(s_tz);

    /* Start SNTP. It syncs once Wi-Fi connectivity is up (the BR is on Wi-Fi anyway); on_sntp_sync
     * then writes UTC back to the RTC. */
    esp_sntp_config_t sntp_cfg = ESP_NETIF_SNTP_DEFAULT_CONFIG("pool.ntp.org");
    sntp_cfg.start = true;
    sntp_cfg.sync_cb = on_sntp_sync;
    if (esp_netif_sntp_init(&sntp_cfg) != ESP_OK) {
        ESP_LOGW(BR_M5TAB5_TAG, "SNTP init failed");
    }
}

bool br_m5tab5_clock_now(struct tm *out)
{
    if (!s_valid || !out) {
        return false;
    }
    time_t now = time(NULL);
    localtime_r(&now, out); /* applies the configured display timezone */
    return true;
}

void br_m5tab5_clock_set_tz(const char *posix_tz)
{
    if (!posix_tz || !posix_tz[0]) {
        return;
    }
    snprintf(s_tz, sizeof(s_tz), "%s", posix_tz);
    apply_tz(s_tz);

    nvs_handle_t h;
    if (nvs_open(BR_TZ_NVS_NS, NVS_READWRITE, &h) == ESP_OK) {
        nvs_set_str(h, BR_TZ_NVS_KEY, s_tz);
        nvs_commit(h);
        nvs_close(h);
        ESP_LOGI(BR_M5TAB5_TAG, "Timezone set to '%s'", s_tz);
    }
}

void br_m5tab5_clock_get_tz(char *out, size_t len)
{
    if (out && len) {
        snprintf(out, len, "%s", s_tz);
    }
}

/* A short list of common zones (label + POSIX TZ string). POSIX TZ sign is inverted from the UTC
 * offset: "CST-8" is UTC+8. Entries with DST rules switch automatically. */
static const br_tz_choice_t s_tz_choices[] = {
    {"UTC", "UTC0"},
    {"London", "GMT0BST,M3.5.0/1,M10.5.0"},
    {"Central Europe", "CET-1CEST,M3.5.0,M10.5.0/3"},
    {"India", "IST-5:30"},
    {"China / Singapore", "CST-8"},
    {"Japan / Korea", "JST-9"},
    {"Australia East", "AEST-10AEDT,M10.1.0,M4.1.0/3"},
    {"US Eastern", "EST5EDT,M3.2.0,M11.1.0"},
    {"US Central", "CST6CDT,M3.2.0,M11.1.0"},
    {"US Pacific", "PST8PDT,M3.2.0,M11.1.0"},
};

const br_tz_choice_t *br_m5tab5_clock_tz_choices(size_t *count)
{
    if (count) {
        *count = sizeof(s_tz_choices) / sizeof(s_tz_choices[0]);
    }
    return s_tz_choices;
}
