/**
 * @file crc32.c
 * @brief Software CRC32 implementation (IEEE 802.3 polynomial)
 *
 * Uses the standard CRC32 polynomial: 0xEDB88320 (reflected)
 * This matches the CRC32 used by zlib, Python's binascii.crc32(), etc.
 *
 * The lookup table is computed at runtime to guarantee correctness.
 */

#include "crc32.h"
#include <stdbool.h>

#define CRC32_POLYNOMIAL  0xEDB88320U

/* CRC32 lookup table - computed at runtime for guaranteed correctness */
static uint32_t crc32_table[256];
static bool crc32_table_initialized = false;

/**
 * @brief Generate the CRC32 lookup table
 *
 * Computes all 256 entries for the reflected polynomial 0xEDB88320.
 * Called automatically on first use.
 */
static void crc32_generate_table(void)
{
    for (uint32_t i = 0; i < 256; i++) {
        uint32_t crc = i;
        for (uint32_t j = 0; j < 8; j++) {
            if (crc & 1) {
                crc = (crc >> 1) ^ CRC32_POLYNOMIAL;
            } else {
                crc = crc >> 1;
            }
        }
        crc32_table[i] = crc;
    }
    crc32_table_initialized = true;
}

uint32_t crc32_calculate(const uint8_t *data, uint32_t length)
{
    uint32_t crc = crc32_init();
    crc = crc32_update(crc, data, length);
    return crc32_finalize(crc);
}

uint32_t crc32_init(void)
{
    if (!crc32_table_initialized) {
        crc32_generate_table();
    }
    return 0xFFFFFFFF;
}

uint32_t crc32_update(uint32_t crc, const uint8_t *data, uint32_t length)
{
    if (!crc32_table_initialized) {
        crc32_generate_table();
    }

    for (uint32_t i = 0; i < length; i++) {
        uint8_t index = (uint8_t)((crc ^ data[i]) & 0xFF);
        crc = (crc >> 8) ^ crc32_table[index];
    }
    return crc;
}

uint32_t crc32_finalize(uint32_t crc)
{
    return crc ^ 0xFFFFFFFF;
}
