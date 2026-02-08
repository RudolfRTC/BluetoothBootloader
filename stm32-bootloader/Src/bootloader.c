/**
 * @file bootloader.c
 * @brief Bootloader core logic implementation
 */

#include "bootloader.h"
#include "flash_driver.h"
#include "ble_ota.h"
#include "crc32.h"
#include "config.h"
#include "main.h"
#include <string.h>

/* Private function prototypes */
static void status_led_init(void);
static void status_led_toggle(void);
static void boot_pin_init(void);
static void deinit_peripherals(void);

void bootloader_run(void)
{
    status_led_init();
    boot_pin_init();

    bool enter_ota = false;

    /* Check 1: Boot pin held low -> force OTA mode */
    if (bootloader_is_boot_pin_active()) {
        enter_ota = true;
    }

    /* Check 2: Application requested update via metadata flag */
    if (bootloader_is_update_requested()) {
        bootloader_clear_update_request();
        enter_ota = true;
    }

    /* Check 3: Validate existing application */
    if (!enter_ota) {
        if (bootloader_validate_application()) {
            /* Application is valid - jump to it */
            bootloader_jump_to_app();
            /* Does not return */
        } else {
            /* No valid application - must enter OTA mode */
            enter_ota = true;
        }
    }

    if (enter_ota) {
        bootloader_enter_ota_mode();
    }

    /* Should not reach here, but if it does, reset */
    bootloader_system_reset();
}

bool bootloader_is_update_requested(void)
{
    app_metadata_t metadata;
    flash_read(METADATA_START_ADDRESS, (uint8_t *)&metadata, sizeof(metadata));
    return (metadata.update_requested == UPDATE_REQUEST_MAGIC);
}

bool bootloader_is_boot_pin_active(void)
{
    /* Boot pin is active LOW with internal pull-up */
    /* Read multiple times for debounce */
    uint32_t active_count = 0;
    for (int i = 0; i < 10; i++) {
        if (HAL_GPIO_ReadPin(BOOT_PIN_PORT, BOOT_PIN) == GPIO_PIN_RESET) {
            active_count++;
        }
        HAL_Delay(1);
    }
    return (active_count >= 7);  /* At least 7 out of 10 reads must be active */
}

bool bootloader_validate_application(void)
{
    app_metadata_t metadata;
    flash_read(METADATA_START_ADDRESS, (uint8_t *)&metadata, sizeof(metadata));

    /* Check if metadata indicates valid application */
    if (metadata.app_valid != APP_VALID_MAGIC) {
        return false;
    }

    /* Check if size is reasonable */
    if (metadata.app_size == 0 || metadata.app_size > APP_MAX_SIZE) {
        return false;
    }

    /* Verify CRC32 of the application */
    uint32_t crc = crc32_init();

    /* Read and CRC in 256-byte chunks to avoid large stack allocation */
    uint8_t buffer[256];
    uint32_t remaining = metadata.app_size;
    uint32_t address = APP_START_ADDRESS;

    while (remaining > 0) {
        uint32_t chunk = (remaining > sizeof(buffer)) ? sizeof(buffer) : remaining;
        flash_read(address, buffer, chunk);
        crc = crc32_update(crc, buffer, chunk);
        address += chunk;
        remaining -= chunk;
    }

    crc = crc32_finalize(crc);

    if (crc != metadata.app_crc32) {
        return false;
    }

    /* Check that the vector table looks reasonable */
    uint32_t sp = *(volatile uint32_t *)APP_START_ADDRESS;
    uint32_t pc = *(volatile uint32_t *)(APP_START_ADDRESS + 4);

    /* Stack pointer should be in RAM (0x20000000 - 0x2001FFFF for F407) */
    if ((sp & 0xFFF00000) != 0x20000000) {
        return false;
    }

    /* Reset handler should be in flash (application region) */
    if (pc < APP_START_ADDRESS || pc > (APP_START_ADDRESS + APP_MAX_SIZE)) {
        return false;
    }

    return true;
}

void bootloader_jump_to_app(void)
{
    /* Get the application's stack pointer and reset handler */
    uint32_t app_stack_pointer = *(volatile uint32_t *)APP_START_ADDRESS;
    uint32_t app_reset_handler = *(volatile uint32_t *)(APP_START_ADDRESS + 4);

    /* Typedef for the application entry point */
    typedef void (*app_entry_t)(void);
    app_entry_t app_entry = (app_entry_t)app_reset_handler;

    /* Deinitialize all peripherals */
    deinit_peripherals();

    /* Disable all interrupts */
    __disable_irq();

    /* Clear all pending interrupts */
    for (uint32_t i = 0; i < 8; i++) {
        NVIC->ICER[i] = 0xFFFFFFFF;
        NVIC->ICPR[i] = 0xFFFFFFFF;
    }

    /* Relocate the vector table to the application */
    SCB->VTOR = APP_START_ADDRESS;

    /* Set the main stack pointer */
    __set_MSP(app_stack_pointer);

    /* Re-enable interrupts */
    __enable_irq();

    /* Jump to application */
    app_entry();

    /* Should never reach here */
    while (1);
}

void bootloader_enter_ota_mode(void)
{
    /* Turn on status LED to indicate OTA mode */
    HAL_GPIO_WritePin(STATUS_LED_PORT, STATUS_LED_PIN, GPIO_PIN_SET);

    /* Initialize BLE OTA service */
    if (!ble_ota_init()) {
        /* BLE init failed - blink LED rapidly */
        Error_Handler();
    }

    /* Main OTA loop */
    while (1) {
        /* Process BLE events */
        ble_ota_process();

        /* Toggle LED slowly to show we're in OTA mode */
        static uint32_t last_toggle = 0;
        uint32_t now = HAL_GetTick();
        if (now - last_toggle >= 500) {
            status_led_toggle();
            last_toggle = now;
        }

        /* Check if transfer is complete */
        if (ble_ota_is_complete()) {
            /* Firmware received and verified successfully */
            HAL_GPIO_WritePin(STATUS_LED_PORT, STATUS_LED_PIN, GPIO_PIN_SET);
            HAL_Delay(1000);

            ble_ota_deinit();
            bootloader_system_reset();
        }

        /* Check for timeout */
        if (ble_ota_check_timeout()) {
            /* Timeout - check if we have a valid app to fall back to */
            ble_ota_deinit();

            if (bootloader_validate_application()) {
                bootloader_jump_to_app();
            } else {
                /* No valid app - restart OTA mode */
                bootloader_system_reset();
            }
        }

        /* Check for errors */
        if (ble_ota_has_error()) {
            /* Error occurred - restart OTA */
            HAL_Delay(2000);
            ble_ota_deinit();
            bootloader_system_reset();
        }
    }
}

bool bootloader_get_fw_version(uint32_t *version_major,
                                uint32_t *version_minor,
                                uint32_t *version_patch)
{
    app_metadata_t metadata;
    flash_read(METADATA_START_ADDRESS, (uint8_t *)&metadata, sizeof(metadata));

    if (metadata.app_valid != APP_VALID_MAGIC) {
        return false;
    }

    if (version_major) *version_major = metadata.fw_version_major;
    if (version_minor) *version_minor = metadata.fw_version_minor;
    if (version_patch) *version_patch = metadata.fw_version_patch;

    return true;
}

void bootloader_request_update(void)
{
    /* Read current metadata */
    app_metadata_t metadata;
    flash_read(METADATA_START_ADDRESS, (uint8_t *)&metadata, sizeof(metadata));

    /* Set update request flag */
    metadata.update_requested = UPDATE_REQUEST_MAGIC;

    /* Write back to flash */
    flash_erase_sector(METADATA_FLASH_SECTOR);
    flash_unlock();
    flash_write(METADATA_START_ADDRESS, (uint8_t *)&metadata, sizeof(metadata));
    flash_lock();
}

void bootloader_clear_update_request(void)
{
    app_metadata_t metadata;
    flash_read(METADATA_START_ADDRESS, (uint8_t *)&metadata, sizeof(metadata));

    if (metadata.update_requested == UPDATE_REQUEST_MAGIC) {
        metadata.update_requested = 0;
        flash_erase_sector(METADATA_FLASH_SECTOR);
        flash_unlock();
        flash_write(METADATA_START_ADDRESS, (uint8_t *)&metadata, sizeof(metadata));
        flash_lock();
    }
}

void bootloader_system_reset(void)
{
    NVIC_SystemReset();
}

/* ============================================================================
 * Private functions
 * ============================================================================ */

static void status_led_init(void)
{
    STATUS_LED_CLK_ENABLE();

    GPIO_InitTypeDef GPIO_InitStruct = {0};
    GPIO_InitStruct.Pin = STATUS_LED_PIN;
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(STATUS_LED_PORT, &GPIO_InitStruct);

    HAL_GPIO_WritePin(STATUS_LED_PORT, STATUS_LED_PIN, GPIO_PIN_RESET);
}

static void status_led_toggle(void)
{
    HAL_GPIO_TogglePin(STATUS_LED_PORT, STATUS_LED_PIN);
}

static void boot_pin_init(void)
{
    BOOT_PIN_CLK_ENABLE();

    GPIO_InitTypeDef GPIO_InitStruct = {0};
    GPIO_InitStruct.Pin = BOOT_PIN;
    GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
    GPIO_InitStruct.Pull = GPIO_PULLUP;
    HAL_GPIO_Init(BOOT_PIN_PORT, &GPIO_InitStruct);

    /* Small delay for pin state to settle */
    HAL_Delay(10);
}

static void deinit_peripherals(void)
{
    /* Deinitialize HAL */
    HAL_DeInit();

    /* Reset SysTick */
    SysTick->CTRL = 0;
    SysTick->LOAD = 0;
    SysTick->VAL = 0;

    /* Disable all GPIO clocks (will be re-enabled by application) */
    __HAL_RCC_GPIOA_CLK_DISABLE();
    __HAL_RCC_GPIOB_CLK_DISABLE();
    __HAL_RCC_GPIOC_CLK_DISABLE();
    __HAL_RCC_GPIOD_CLK_DISABLE();
    __HAL_RCC_GPIOE_CLK_DISABLE();
    __HAL_RCC_SPI1_CLK_DISABLE();
}
