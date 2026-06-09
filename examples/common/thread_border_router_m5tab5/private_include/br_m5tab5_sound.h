/*
 * SPDX-FileCopyrightText: 2026 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: CC0-1.0
 *
 */

#pragma once

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    BR_TONE_BOOT,    /* startup (not auto-played — avoids stacking current on the boot inrush) */
    BR_TONE_CONNECT, /* Wi-Fi connected           */
    BR_TONE_ERROR,   /* something went wrong      */
    BR_TONE_DEVICE,  /* a device joined           */
} br_tone_t;

/* Initialise the speaker codec (fail-soft: if anything fails, sounds are silently disabled). Call
 * once at startup, after the display init inrush has settled. */
void br_m5tab5_sound_init(void);

/* Queue a short chime. Non-blocking and no-op when audio is unavailable, so it is safe to call from
 * UI callbacks. Tones are kept short and quiet (volume capped, amp powered only for the tone) to
 * protect the small battery from brownout. */
void br_m5tab5_sound_play(br_tone_t tone);

#ifdef __cplusplus
} /* extern "C" */
#endif
