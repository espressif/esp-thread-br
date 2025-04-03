/*
 * SPDX-FileCopyrightText: 2025 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "esp_ot_epskc_key.h"

#include "esp_random.h"
#include "openthread/cli.h"
#include "openthread/verhoeff_checksum.h"

static void generate_random_digits(char *output, size_t length)
{
    for (size_t i = 0; i < length; ++i) {
        uint32_t rand_num = esp_random();  // Get a random 32-bit number
        output[i] = '0' + (rand_num % 10); // Convert to digit (0–9)
    }
    output[length] = '\0'; // Null-terminate
}

otError esp_ot_process_epskc_key(void *aContext, uint8_t aArgsLength, char *aArgs[])
{
    (void)(aContext);
    (void)(aArgsLength);
    (void)(aArgs);

    char random_digits[9]; // 8 digits + null terminator
    char checksum;

    generate_random_digits(random_digits, 8);
    otVerhoeffChecksumCalculate(random_digits, &checksum);

    otCliOutputFormat("%s%c\n", random_digits, checksum);

    return OT_ERROR_NONE;
}