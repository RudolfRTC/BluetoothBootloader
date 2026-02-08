/**
 * @file ble_ota.h
 * @brief BLE OTA (Over-The-Air) firmware update service using BlueNRG-M0A
 */

#ifndef BLE_OTA_H
#define BLE_OTA_H

#include <stdint.h>
#include <stdbool.h>

/* ============================================================================
 * OTA BLE Service UUIDs (128-bit custom UUIDs)
 * ============================================================================ */

/* OTA Service:     0000fe20-cc7a-482a-984a-7f2ed5b3e58f */
/* Control Char:    0000fe22-cc7a-482a-984a-7f2ed5b3e58f */
/* Data Char:       0000fe24-cc7a-482a-984a-7f2ed5b3e58f */
/* Status Char:     0000fe26-cc7a-482a-984a-7f2ed5b3e58f */
/* Version Char:    0000fe28-cc7a-482a-984a-7f2ed5b3e58f */

/* ============================================================================
 * OTA Control Commands (written to Control characteristic by mobile app)
 * ============================================================================ */

#define OTA_CMD_START_UPDATE        0x01    /* Start firmware update */
#define OTA_CMD_STOP_UPDATE         0x02    /* Cancel firmware update */
#define OTA_CMD_VERIFY              0x03    /* Verify received firmware */
#define OTA_CMD_RESET               0x04    /* Reset device */
#define OTA_CMD_GET_INFO            0x05    /* Request device info */

/* ============================================================================
 * OTA Status Codes (sent via Status characteristic notification)
 * ============================================================================ */

#define OTA_STATUS_IDLE             0x00
#define OTA_STATUS_READY            0x01    /* Ready to receive firmware */
#define OTA_STATUS_RECEIVING        0x02    /* Receiving firmware data */
#define OTA_STATUS_VERIFYING        0x03    /* Verifying firmware CRC */
#define OTA_STATUS_SUCCESS          0x04    /* Update completed successfully */
#define OTA_STATUS_ERROR_CRC        0x10    /* CRC verification failed */
#define OTA_STATUS_ERROR_SIZE       0x11    /* Firmware too large */
#define OTA_STATUS_ERROR_FLASH      0x12    /* Flash write error */
#define OTA_STATUS_ERROR_SEQUENCE   0x13    /* Packet sequence error */
#define OTA_STATUS_ERROR_TIMEOUT    0x14    /* Transfer timeout */
#define OTA_STATUS_ERROR_UNKNOWN    0x1F    /* Unknown error */

/* ============================================================================
 * OTA Start Update Packet Format
 * ============================================================================
 *
 * Sent as payload of OTA_CMD_START_UPDATE:
 *   Byte 0:     Command (0x01)
 *   Byte 1-4:   Total firmware size (uint32_t, little-endian)
 *   Byte 5-8:   Firmware CRC32 (uint32_t, little-endian)
 *   Byte 9-10:  Version major (uint16_t, little-endian)
 *   Byte 11-12: Version minor (uint16_t, little-endian)
 *   Byte 13-14: Version patch (uint16_t, little-endian)
 * ============================================================================ */

typedef struct {
    uint32_t total_size;
    uint32_t expected_crc32;
    uint16_t version_major;
    uint16_t version_minor;
    uint16_t version_patch;
} ota_start_params_t;

/* ============================================================================
 * OTA Data Packet Format
 * ============================================================================
 *
 * Written to Data characteristic:
 *   Byte 0-3:   Packet sequence number (uint32_t, little-endian)
 *   Byte 4-N:   Firmware data (up to OTA_CHUNK_SIZE - 4 bytes)
 * ============================================================================ */

/* ============================================================================
 * OTA State Machine
 * ============================================================================ */

typedef enum {
    OTA_STATE_IDLE = 0,
    OTA_STATE_WAITING_FOR_START,
    OTA_STATE_ERASING,
    OTA_STATE_RECEIVING,
    OTA_STATE_VERIFYING,
    OTA_STATE_COMPLETE,
    OTA_STATE_ERROR,
} ota_state_t;

typedef struct {
    ota_state_t state;
    uint32_t    total_size;
    uint32_t    received_size;
    uint32_t    expected_crc32;
    uint32_t    next_sequence;
    uint16_t    version_major;
    uint16_t    version_minor;
    uint16_t    version_patch;
    uint32_t    last_activity_tick;
    uint8_t     error_code;
} ota_context_t;

/* ============================================================================
 * Public API
 * ============================================================================ */

/**
 * @brief Initialize the BLE OTA service
 * @return true on success
 *
 * This function:
 * 1. Initializes the BlueNRG-M0A module via SPI
 * 2. Configures the BLE stack
 * 3. Creates the OTA GATT service and characteristics
 * 4. Starts advertising
 */
bool ble_ota_init(void);

/**
 * @brief Process BLE events (call in main loop)
 *
 * Handles incoming BLE events from the BlueNRG module,
 * processes OTA commands and data.
 */
void ble_ota_process(void);

/**
 * @brief Get current OTA state
 * @return Current OTA state
 */
ota_state_t ble_ota_get_state(void);

/**
 * @brief Check if OTA transfer is complete and verified
 * @return true if firmware was successfully received and verified
 */
bool ble_ota_is_complete(void);

/**
 * @brief Check if OTA has encountered an error
 * @return true if an error occurred
 */
bool ble_ota_has_error(void);

/**
 * @brief Get transfer progress percentage
 * @return Progress 0-100
 */
uint8_t ble_ota_get_progress(void);

/**
 * @brief Check for timeout
 * @return true if transfer has timed out
 */
bool ble_ota_check_timeout(void);

/**
 * @brief Deinitialize BLE OTA service
 */
void ble_ota_deinit(void);

#endif /* BLE_OTA_H */
