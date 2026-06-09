/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: CC0-1.0
 *
 */

#pragma once

#include <stdbool.h>
#include <time.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Wall-clock for the UI. Backed by the RX8130 RTC (battery-kept across reboots); a later phase adds
 * SNTP sync + write-back when Wi-Fi is up. Call once at startup (after bsp_i2c is up). */
void br_m5tab5_clock_init(void);

/* Fill `out` with the current local time. Returns false (and leaves `out` untouched) when no valid
 * time source is available yet (fresh RTC / power-loss, before any sync) — callers show "--:--". */
bool br_m5tab5_clock_now(struct tm *out);

/* Set the display timezone from a POSIX TZ string (e.g. "UTC0", "CST-8", "EST5EDT,M3.2.0,M11.1.0").
 * Applied immediately (so br_m5tab5_clock_now reflects it) and persisted in NVS so it survives reboots.
 * The RTC and system clock stay in UTC; only the local-time conversion changes. */
void br_m5tab5_clock_set_tz(const char *posix_tz);

/* Copy the currently configured POSIX TZ string into `out` (used to mark the active choice in the UI). */
void br_m5tab5_clock_get_tz(char *out, size_t len);

/* A selectable timezone (human label + POSIX TZ string), shared by the Settings picker and onboarding. */
typedef struct {
    const char *label;
    const char *tz;
} br_tz_choice_t;

/* Return the timezone choice table and its length (single source of truth for the UI pickers). */
const br_tz_choice_t *br_m5tab5_clock_tz_choices(size_t *count);

#ifdef __cplusplus
} /* extern "C" */
#endif
