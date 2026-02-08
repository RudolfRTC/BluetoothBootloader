/**
 * @file flash_driver.h
 * @brief Internal flash memory driver for STM32F4xx
 */

#ifndef FLASH_DRIVER_H
#define FLASH_DRIVER_H

#include <stdint.h>
#include <stdbool.h>

/**
 * @brief Erase a flash sector
 * @param sector Sector number (0-11 for STM32F407)
 * @return true on success
 */
bool flash_erase_sector(uint32_t sector);

/**
 * @brief Erase multiple flash sectors
 * @param first_sector First sector to erase
 * @param last_sector Last sector to erase (inclusive)
 * @return true if all sectors erased successfully
 */
bool flash_erase_sectors(uint32_t first_sector, uint32_t last_sector);

/**
 * @brief Write data to flash memory
 * @param address Destination address (must be word-aligned)
 * @param data Source data buffer
 * @param length Number of bytes to write (will be rounded up to words)
 * @return true on success
 */
bool flash_write(uint32_t address, const uint8_t *data, uint32_t length);

/**
 * @brief Read data from flash memory
 * @param address Source address
 * @param data Destination buffer
 * @param length Number of bytes to read
 */
void flash_read(uint32_t address, uint8_t *data, uint32_t length);

/**
 * @brief Unlock flash for writing
 * @return true on success
 */
bool flash_unlock(void);

/**
 * @brief Lock flash after writing
 */
void flash_lock(void);

/**
 * @brief Get the sector number for a given address
 * @param address Flash address
 * @return Sector number or -1 if invalid
 */
int32_t flash_get_sector(uint32_t address);

#endif /* FLASH_DRIVER_H */
