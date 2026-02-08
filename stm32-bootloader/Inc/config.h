/**
 * @file config.h
 * @brief Bootloader configuration - Flash layout and BLE settings
 *
 * Adjust these values for your specific STM32 variant and flash size.
 * Default configuration is for STM32F407VG (1MB flash).
 */

#ifndef CONFIG_H
#define CONFIG_H

#include <stdint.h>

/* ============================================================================
 * FLASH MEMORY LAYOUT
 * ============================================================================
 *
 * STM32F407VG Flash (1MB):
 *
 *  Address         Size    Content
 *  ------------------------------------------
 *  0x08000000      64KB    Bootloader (Sectors 0-3)
 *  0x08010000      64KB    Metadata / Config (Sector 4)
 *  0x08020000      896KB   Application (Sectors 5-11)
 *
 * Metadata sector stores:
 *  - Application validity flag
 *  - Application size
 *  - Application CRC32
 *  - Firmware version
 *  - Update request flag
 * ============================================================================
 */

/* Bootloader flash region */
#define BOOTLOADER_START_ADDRESS    0x08000000U
#define BOOTLOADER_SIZE             (64 * 1024)     /* 64 KB */

/* Metadata flash region (Sector 4) */
#define METADATA_START_ADDRESS      0x08010000U
#define METADATA_SIZE               (64 * 1024)     /* 64 KB */
#define METADATA_FLASH_SECTOR       4

/* Application flash region */
#define APP_START_ADDRESS           0x08020000U
#define APP_MAX_SIZE                (896 * 1024)    /* 896 KB */
#define APP_FIRST_FLASH_SECTOR      5
#define APP_LAST_FLASH_SECTOR       11

/* ============================================================================
 * APPLICATION METADATA STRUCTURE (stored at METADATA_START_ADDRESS)
 * ============================================================================ */

#define APP_VALID_MAGIC             0xDEADBEEFU
#define UPDATE_REQUEST_MAGIC        0xA5A5A5A5U

typedef struct {
    uint32_t app_valid;             /* APP_VALID_MAGIC if valid */
    uint32_t app_size;              /* Application size in bytes */
    uint32_t app_crc32;            /* CRC32 of the application binary */
    uint32_t fw_version_major;     /* Firmware major version */
    uint32_t fw_version_minor;     /* Firmware minor version */
    uint32_t fw_version_patch;     /* Firmware patch version */
    uint32_t update_requested;     /* UPDATE_REQUEST_MAGIC to enter update mode */
    uint32_t reserved[9];         /* Reserved for future use */
} app_metadata_t;

/* ============================================================================
 * BLE CONFIGURATION
 * ============================================================================ */

/* BlueNRG-M0A SPI interface pins (adjust for your hardware) */
#define BLUENRG_SPI                 SPI1
#define BLUENRG_SPI_CLK_ENABLE()    __HAL_RCC_SPI1_CLK_ENABLE()

#define BLUENRG_SPI_SCK_PIN         GPIO_PIN_5
#define BLUENRG_SPI_SCK_PORT        GPIOA
#define BLUENRG_SPI_MISO_PIN        GPIO_PIN_6
#define BLUENRG_SPI_MISO_PORT       GPIOA
#define BLUENRG_SPI_MOSI_PIN        GPIO_PIN_7
#define BLUENRG_SPI_MOSI_PORT       GPIOA

#define BLUENRG_CS_PIN              GPIO_PIN_0
#define BLUENRG_CS_PORT             GPIOA
#define BLUENRG_IRQ_PIN             GPIO_PIN_1
#define BLUENRG_IRQ_PORT            GPIOA
#define BLUENRG_RST_PIN             GPIO_PIN_2
#define BLUENRG_RST_PORT            GPIOA

/* BLE Device name (max 8 chars for advertising) */
#define BLE_DEVICE_NAME             "STM32OTA"

/* BLE connection parameters */
#define BLE_CONN_INTERVAL_MIN       8       /* 10ms (8 * 1.25ms) */
#define BLE_CONN_INTERVAL_MAX       16      /* 20ms (16 * 1.25ms) */
#define BLE_SLAVE_LATENCY           0
#define BLE_SUPERVISION_TIMEOUT     400     /* 4s (400 * 10ms) */

/* OTA transfer chunk size (must match mobile app) */
#define OTA_CHUNK_SIZE              240     /* bytes per BLE write */

/* Timeout for OTA update (ms) - device reboots if no data received */
#define OTA_TIMEOUT_MS              30000   /* 30 seconds */

/* ============================================================================
 * BOOTLOADER BEHAVIOR
 * ============================================================================ */

/* GPIO pin to force bootloader mode (active LOW with internal pull-up) */
#define BOOT_PIN                    GPIO_PIN_0
#define BOOT_PIN_PORT               GPIOB
#define BOOT_PIN_CLK_ENABLE()       __HAL_RCC_GPIOB_CLK_ENABLE()

/* LED for status indication (optional) */
#define STATUS_LED_PIN              GPIO_PIN_13
#define STATUS_LED_PORT             GPIOD
#define STATUS_LED_CLK_ENABLE()     __HAL_RCC_GPIOD_CLK_ENABLE()

/* Watchdog timeout (0 to disable) */
#define BOOTLOADER_WATCHDOG_MS      0

#endif /* CONFIG_H */
