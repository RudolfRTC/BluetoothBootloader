/**
 * @file crc32.h
 * @brief CRC32 calculation for firmware verification
 */

#ifndef CRC32_H
#define CRC32_H

#include <stdint.h>

/**
 * @brief Calculate CRC32 of a data buffer
 * @param data Pointer to data
 * @param length Number of bytes
 * @return CRC32 value
 */
uint32_t crc32_calculate(const uint8_t *data, uint32_t length);

/**
 * @brief Start incremental CRC32 calculation
 * @return Initial CRC32 state
 */
uint32_t crc32_init(void);

/**
 * @brief Update CRC32 with additional data
 * @param crc Current CRC32 state
 * @param data Pointer to data
 * @param length Number of bytes
 * @return Updated CRC32 state
 */
uint32_t crc32_update(uint32_t crc, const uint8_t *data, uint32_t length);

/**
 * @brief Finalize CRC32 calculation
 * @param crc Current CRC32 state
 * @return Final CRC32 value
 */
uint32_t crc32_finalize(uint32_t crc);

#endif /* CRC32_H */
