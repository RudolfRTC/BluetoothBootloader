/**
 * @file bootloader.h
 * @brief Main bootloader logic - decides whether to run app or enter OTA mode
 */

#ifndef BOOTLOADER_H
#define BOOTLOADER_H

#include <stdint.h>
#include <stdbool.h>

/**
 * @brief Bootloader entry point - call from main()
 *
 * This function:
 * 1. Checks if update mode is requested (via flag or GPIO)
 * 2. Validates the application (CRC check)
 * 3. Either enters OTA update mode or jumps to application
 */
void bootloader_run(void);

/**
 * @brief Check if a firmware update has been requested
 * @return true if update was requested via metadata flag
 */
bool bootloader_is_update_requested(void);

/**
 * @brief Check if the boot pin is held low (force bootloader mode)
 * @return true if boot pin is active (held low)
 */
bool bootloader_is_boot_pin_active(void);

/**
 * @brief Validate the application in flash
 * @return true if application CRC matches and valid magic is set
 */
bool bootloader_validate_application(void);

/**
 * @brief Jump to the application code
 *
 * This function does not return. It:
 * 1. Deinitializes all peripherals
 * 2. Sets the MSP to the application's stack pointer
 * 3. Jumps to the application's reset handler
 */
void bootloader_jump_to_app(void);

/**
 * @brief Enter OTA update mode
 *
 * Initializes BLE and waits for firmware transfer from mobile app.
 * After successful transfer, reboots to run the new firmware.
 */
void bootloader_enter_ota_mode(void);

/**
 * @brief Read current application metadata
 * @param version_major Output: major version (NULL to skip)
 * @param version_minor Output: minor version (NULL to skip)
 * @param version_patch Output: patch version (NULL to skip)
 * @return true if metadata is valid
 */
bool bootloader_get_fw_version(uint32_t *version_major,
                                uint32_t *version_minor,
                                uint32_t *version_patch);

/**
 * @brief Request firmware update on next boot
 *
 * Sets the update request flag in metadata.
 * Call this from the application to trigger OTA mode on next reboot.
 */
void bootloader_request_update(void);

/**
 * @brief Clear the update request flag
 */
void bootloader_clear_update_request(void);

/**
 * @brief System reset
 */
void bootloader_system_reset(void);

#endif /* BOOTLOADER_H */
