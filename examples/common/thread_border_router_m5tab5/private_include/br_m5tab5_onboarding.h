/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: CC0-1.0
 *
 */

#pragma once

#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Has the first-run onboarding (timezone + home name) been completed? Persisted in NVS. */
bool br_m5tab5_onboarding_done(void);

/* Run the first-run onboarding wizard: choose timezone -> enter home name -> finish. Marks onboarding
 * done and shows the home. Intended to run once, right after the very first Wi-Fi connection. */
void br_m5tab5_onboarding_run(void);

/* Copy the configured home name into `out` (empty string if none set, e.g. the user skipped it). */
void br_m5tab5_home_name_get(char *out, size_t len);

/* Reusable timezone picker page: applies + persists the chosen zone, then calls on_done(). The back
 * control also calls on_done() (treated as "keep current / skip"). Shared by Settings and onboarding. */
void br_m5tab5_tz_picker_show(void (*on_done)(void));

/* Reusable home-name editor page (text field + on-screen keyboard). The keyboard check saves the name,
 * the keyboard X skips (leaves it unchanged); either way the Glance title is refreshed and on_done()
 * is called. Shared by Settings and onboarding. */
void br_m5tab5_name_editor_show(void (*on_done)(void));

#ifdef __cplusplus
} /* extern "C" */
#endif
