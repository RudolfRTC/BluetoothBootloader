/**
 * @file flash_driver.c
 * @brief Internal flash memory driver for STM32F4xx
 */

#include "flash_driver.h"
#include "main.h"
#include <string.h>

bool flash_erase_sector(uint32_t sector)
{
    HAL_StatusTypeDef status;
    FLASH_EraseInitTypeDef erase_init;
    uint32_t sector_error;

    if (flash_unlock() == false) {
        return false;
    }

    erase_init.TypeErase = FLASH_TYPEERASE_SECTORS;
    erase_init.VoltageRange = FLASH_VOLTAGE_RANGE_3;   /* 2.7V - 3.6V */
    erase_init.Sector = sector;
    erase_init.NbSectors = 1;

    status = HAL_FLASHEx_Erase(&erase_init, &sector_error);

    flash_lock();

    return (status == HAL_OK);
}

bool flash_erase_sectors(uint32_t first_sector, uint32_t last_sector)
{
    HAL_StatusTypeDef status;
    FLASH_EraseInitTypeDef erase_init;
    uint32_t sector_error;

    if (first_sector > last_sector) {
        return false;
    }

    if (flash_unlock() == false) {
        return false;
    }

    erase_init.TypeErase = FLASH_TYPEERASE_SECTORS;
    erase_init.VoltageRange = FLASH_VOLTAGE_RANGE_3;
    erase_init.Sector = first_sector;
    erase_init.NbSectors = last_sector - first_sector + 1;

    status = HAL_FLASHEx_Erase(&erase_init, &sector_error);

    flash_lock();

    return (status == HAL_OK);
}

bool flash_write(uint32_t address, const uint8_t *data, uint32_t length)
{
    HAL_StatusTypeDef status = HAL_OK;

    /* Write word by word (4 bytes at a time) */
    uint32_t i = 0;
    while (i < length && status == HAL_OK) {
        uint32_t word = 0xFFFFFFFF;

        /* Build a word from available bytes */
        uint32_t remaining = length - i;
        uint32_t bytes_to_copy = (remaining >= 4) ? 4 : remaining;
        memcpy(&word, &data[i], bytes_to_copy);

        status = HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD, address + i, word);
        i += 4;
    }

    return (status == HAL_OK);
}

void flash_read(uint32_t address, uint8_t *data, uint32_t length)
{
    memcpy(data, (const void *)address, length);
}

bool flash_unlock(void)
{
    return (HAL_FLASH_Unlock() == HAL_OK);
}

void flash_lock(void)
{
    HAL_FLASH_Lock();
}

int32_t flash_get_sector(uint32_t address)
{
    /*
     * STM32F407 flash sector map:
     * Sector 0:  0x08000000 - 0x08003FFF (16KB)
     * Sector 1:  0x08004000 - 0x08007FFF (16KB)
     * Sector 2:  0x08008000 - 0x0800BFFF (16KB)
     * Sector 3:  0x0800C000 - 0x0800FFFF (16KB)
     * Sector 4:  0x08010000 - 0x0801FFFF (64KB)
     * Sector 5:  0x08020000 - 0x0803FFFF (128KB)
     * Sector 6:  0x08040000 - 0x0805FFFF (128KB)
     * Sector 7:  0x08060000 - 0x0807FFFF (128KB)
     * Sector 8:  0x08080000 - 0x0809FFFF (128KB)
     * Sector 9:  0x080A0000 - 0x080BFFFF (128KB)
     * Sector 10: 0x080C0000 - 0x080DFFFF (128KB)
     * Sector 11: 0x080E0000 - 0x080FFFFF (128KB)
     */

    if (address < 0x08004000) return 0;
    if (address < 0x08008000) return 1;
    if (address < 0x0800C000) return 2;
    if (address < 0x08010000) return 3;
    if (address < 0x08020000) return 4;
    if (address < 0x08040000) return 5;
    if (address < 0x08060000) return 6;
    if (address < 0x08080000) return 7;
    if (address < 0x080A0000) return 8;
    if (address < 0x080C0000) return 9;
    if (address < 0x080E0000) return 10;
    if (address < 0x08100000) return 11;

    return -1;
}
