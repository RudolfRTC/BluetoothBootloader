/**
 * @file example_app_ota_trigger.c
 * @brief Example: How to trigger OTA update from your application
 *
 * Include this pattern in your application to allow triggering
 * a firmware update from within your running application.
 *
 * When the user or your app logic decides to update firmware:
 * 1. Write UPDATE_REQUEST_MAGIC to the metadata sector
 * 2. Perform a system reset
 * 3. The bootloader will see the flag and enter OTA mode
 */

#include "stm32f4xx_hal.h"
#include <string.h>

/* These must match the bootloader's config.h values */
#define METADATA_START_ADDRESS  0x08010000U
#define METADATA_FLASH_SECTOR   4
#define UPDATE_REQUEST_MAGIC    0xA5A5A5A5U
#define APP_VALID_MAGIC         0xDEADBEEFU

typedef struct {
    uint32_t app_valid;
    uint32_t app_size;
    uint32_t app_crc32;
    uint32_t fw_version_major;
    uint32_t fw_version_minor;
    uint32_t fw_version_patch;
    uint32_t update_requested;
    uint32_t reserved[9];
} app_metadata_t;

/**
 * @brief Request OTA firmware update and reboot into bootloader
 *
 * Call this function when you want to trigger a firmware update.
 * The device will reboot into bootloader OTA mode.
 */
void app_request_ota_update(void)
{
    /* Read current metadata */
    app_metadata_t metadata;
    memcpy(&metadata, (void *)METADATA_START_ADDRESS, sizeof(metadata));

    /* Set the update request flag */
    metadata.update_requested = UPDATE_REQUEST_MAGIC;

    /* Erase metadata sector and write back with update flag */
    HAL_FLASH_Unlock();

    FLASH_EraseInitTypeDef erase_init;
    uint32_t sector_error;
    erase_init.TypeErase = FLASH_TYPEERASE_SECTORS;
    erase_init.VoltageRange = FLASH_VOLTAGE_RANGE_3;
    erase_init.Sector = METADATA_FLASH_SECTOR;
    erase_init.NbSectors = 1;
    HAL_FLASHEx_Erase(&erase_init, &sector_error);

    /* Write metadata back word by word */
    uint32_t *src = (uint32_t *)&metadata;
    uint32_t addr = METADATA_START_ADDRESS;
    for (uint32_t i = 0; i < sizeof(metadata) / 4; i++) {
        HAL_FLASH_Program(FLASH_TYPEPROGRAM_WORD, addr, src[i]);
        addr += 4;
    }

    HAL_FLASH_Lock();

    /* Reset the system - bootloader will enter OTA mode */
    HAL_Delay(100);
    NVIC_SystemReset();
}

/**
 * @brief IMPORTANT: Add this to your application's SystemInit or early main()
 *
 * The vector table must be relocated to the application's start address,
 * since the bootloader set it up for its own use.
 */
void app_relocate_vector_table(void)
{
    /* Set VTOR to application start address */
    SCB->VTOR = 0x08020000U;
}

/*
 * Example usage in your application's main():
 *
 * int main(void)
 * {
 *     // FIRST THING: Relocate vector table
 *     app_relocate_vector_table();
 *
 *     // Normal application initialization
 *     HAL_Init();
 *     SystemClock_Config();
 *
 *     // ... your application code ...
 *
 *     while (1) {
 *         // ... your main loop ...
 *
 *         // When you want to trigger OTA update:
 *         if (user_pressed_update_button()) {
 *             app_request_ota_update();  // This will reboot into bootloader
 *         }
 *     }
 * }
 */
