/**
 * @file ble_ota.c
 * @brief BLE OTA firmware update service using BlueNRG-M0A
 *
 * This implementation uses the BlueNRG ACI (Application Controller Interface)
 * to communicate with the BlueNRG-M0A module over SPI.
 *
 * Required: BlueNRG-M0A SDK from ST (X-CUBE-BLE1 or STSW-BLUENRG-DK)
 * Add these to your project:
 *   - BlueNRG-M0A/includes/
 *   - BlueNRG-M0A/hci/
 *   - BlueNRG-M0A/utils/
 */

#include "ble_ota.h"
#include "flash_driver.h"
#include "bootloader.h"
#include "crc32.h"
#include "config.h"
#include "main.h"
#include <string.h>

/*
 * ============================================================================
 * BlueNRG-M0A ACI includes
 *
 * These headers come from the ST BlueNRG SDK. You must add them to your
 * project's include path. If using STM32CubeMX with X-CUBE-BLE1 package,
 * they are automatically included.
 *
 * If you don't have the SDK yet, download X-CUBE-BLE1 from st.com
 * ============================================================================
 */
#include "hci.h"
#include "hci_le.h"
#include "hci_tl.h"
#include "bluenrg_utils.h"
#include "bluenrg_gatt_server.h"
#include "bluenrg_gap.h"
#include "bluenrg_gap_aci.h"
#include "bluenrg_gatt_aci.h"
#include "bluenrg_hal_aci.h"
#include "sm.h"

/* ============================================================================
 * Private defines
 * ============================================================================ */

/* OTA Service UUIDs (128-bit) */
static const uint8_t ota_service_uuid[16] = {
    0x8F, 0xE5, 0xB3, 0xD5, 0x2E, 0x7F, 0x4A, 0x98,
    0x2A, 0x48, 0x7A, 0xCC, 0x20, 0xFE, 0x00, 0x00
};

static const uint8_t ota_control_char_uuid[16] = {
    0x8F, 0xE5, 0xB3, 0xD5, 0x2E, 0x7F, 0x4A, 0x98,
    0x2A, 0x48, 0x7A, 0xCC, 0x22, 0xFE, 0x00, 0x00
};

static const uint8_t ota_data_char_uuid[16] = {
    0x8F, 0xE5, 0xB3, 0xD5, 0x2E, 0x7F, 0x4A, 0x98,
    0x2A, 0x48, 0x7A, 0xCC, 0x24, 0xFE, 0x00, 0x00
};

static const uint8_t ota_status_char_uuid[16] = {
    0x8F, 0xE5, 0xB3, 0xD5, 0x2E, 0x7F, 0x4A, 0x98,
    0x2A, 0x48, 0x7A, 0xCC, 0x26, 0xFE, 0x00, 0x00
};

static const uint8_t ota_version_char_uuid[16] = {
    0x8F, 0xE5, 0xB3, 0xD5, 0x2E, 0x7F, 0x4A, 0x98,
    0x2A, 0x48, 0x7A, 0xCC, 0x28, 0xFE, 0x00, 0x00
};

/* ============================================================================
 * Private variables
 * ============================================================================ */

static ota_context_t ota_ctx;

/* GATT handles */
static uint16_t ota_service_handle;
static uint16_t ota_control_char_handle;
static uint16_t ota_data_char_handle;
static uint16_t ota_status_char_handle;
static uint16_t ota_version_char_handle;

static uint16_t ble_connection_handle = 0;
static volatile bool ble_connected = false;

/* CRC32 running calculation */
static uint32_t running_crc;

/* ============================================================================
 * Private function prototypes
 * ============================================================================ */

static bool ble_init_module(void);
static bool ble_configure_gap(void);
static bool ble_add_ota_service(void);
static bool ble_start_advertising(void);
static void ble_handle_control_write(const uint8_t *data, uint8_t length);
static void ble_handle_data_write(const uint8_t *data, uint16_t length);
static void ble_send_status(uint8_t status_code);
static void ble_send_progress(uint8_t progress);
static bool ota_start_transfer(const ota_start_params_t *params);
static bool ota_process_data_chunk(uint32_t sequence, const uint8_t *data, uint16_t length);
static bool ota_verify_firmware(void);
static void ota_finalize(void);

/* ============================================================================
 * Public API Implementation
 * ============================================================================ */

bool ble_ota_init(void)
{
    /* Initialize OTA context */
    memset(&ota_ctx, 0, sizeof(ota_ctx));
    ota_ctx.state = OTA_STATE_WAITING_FOR_START;
    ota_ctx.last_activity_tick = HAL_GetTick();

    /* Initialize BlueNRG-M0A module */
    if (!ble_init_module()) {
        return false;
    }

    /* Configure GAP (advertising name, etc.) */
    if (!ble_configure_gap()) {
        return false;
    }

    /* Add OTA GATT service */
    if (!ble_add_ota_service()) {
        return false;
    }

    /* Start advertising */
    if (!ble_start_advertising()) {
        return false;
    }

    return true;
}

void ble_ota_process(void)
{
    /* Process incoming HCI events from BlueNRG */
    hci_user_evt_proc();
}

ota_state_t ble_ota_get_state(void)
{
    return ota_ctx.state;
}

bool ble_ota_is_complete(void)
{
    return (ota_ctx.state == OTA_STATE_COMPLETE);
}

bool ble_ota_has_error(void)
{
    return (ota_ctx.state == OTA_STATE_ERROR);
}

uint8_t ble_ota_get_progress(void)
{
    if (ota_ctx.total_size == 0) return 0;
    return (uint8_t)((ota_ctx.received_size * 100) / ota_ctx.total_size);
}

bool ble_ota_check_timeout(void)
{
    if (OTA_TIMEOUT_MS == 0) return false;

    uint32_t elapsed = HAL_GetTick() - ota_ctx.last_activity_tick;
    if (elapsed > OTA_TIMEOUT_MS && ota_ctx.state == OTA_STATE_RECEIVING) {
        ota_ctx.state = OTA_STATE_ERROR;
        ota_ctx.error_code = OTA_STATUS_ERROR_TIMEOUT;
        ble_send_status(OTA_STATUS_ERROR_TIMEOUT);
        return true;
    }
    return false;
}

void ble_ota_deinit(void)
{
    /* Disconnect if connected */
    if (ble_connected) {
        aci_gap_terminate(ble_connection_handle, 0x13);
        HAL_Delay(100);
    }

    /* Reset BlueNRG module */
    HAL_GPIO_WritePin(BLUENRG_RST_PORT, BLUENRG_RST_PIN, GPIO_PIN_RESET);
    HAL_Delay(10);
    HAL_GPIO_WritePin(BLUENRG_RST_PORT, BLUENRG_RST_PIN, GPIO_PIN_SET);
    HAL_Delay(100);
}

/* ============================================================================
 * BlueNRG Event Callbacks
 *
 * These are called by the BlueNRG HCI layer when events occur.
 * ============================================================================ */

/**
 * @brief Called when a BLE connection is established
 */
void hci_le_connection_complete_event(uint8_t Status,
                                       uint16_t Connection_Handle,
                                       uint8_t Role,
                                       uint8_t Peer_Address_Type,
                                       uint8_t Peer_Address[6],
                                       uint16_t Conn_Interval,
                                       uint16_t Conn_Latency,
                                       uint16_t Supervision_Timeout,
                                       uint8_t Master_Clock_Accuracy)
{
    if (Status == 0) {
        ble_connection_handle = Connection_Handle;
        ble_connected = true;
        ota_ctx.last_activity_tick = HAL_GetTick();
    }
}

/**
 * @brief Called when a BLE connection is terminated
 */
void hci_disconnection_complete_event(uint8_t Status,
                                       uint16_t Connection_Handle,
                                       uint8_t Reason)
{
    ble_connected = false;
    ble_connection_handle = 0;

    /* If we were in the middle of a transfer, mark as error */
    if (ota_ctx.state == OTA_STATE_RECEIVING) {
        ota_ctx.state = OTA_STATE_ERROR;
    }

    /* Restart advertising if not complete */
    if (ota_ctx.state != OTA_STATE_COMPLETE) {
        ble_start_advertising();
    }
}

/**
 * @brief Called when a GATT attribute is modified (write from central)
 */
void aci_gatt_attribute_modified_event(uint16_t Connection_Handle,
                                        uint16_t Attr_Handle,
                                        uint16_t Offset,
                                        uint16_t Attr_Data_Length,
                                        uint8_t Attr_Data[])
{
    ota_ctx.last_activity_tick = HAL_GetTick();

    /* Control characteristic written */
    if (Attr_Handle == ota_control_char_handle + 1) {
        ble_handle_control_write(Attr_Data, Attr_Data_Length);
    }
    /* Data characteristic written */
    else if (Attr_Handle == ota_data_char_handle + 1) {
        ble_handle_data_write(Attr_Data, Attr_Data_Length);
    }
}

/* ============================================================================
 * Private Implementation
 * ============================================================================ */

static bool ble_init_module(void)
{
    /* Initialize SPI GPIO pins */
    __HAL_RCC_GPIOA_CLK_ENABLE();

    GPIO_InitTypeDef GPIO_InitStruct = {0};

    /* CS pin */
    GPIO_InitStruct.Pin = BLUENRG_CS_PIN;
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;
    HAL_GPIO_Init(BLUENRG_CS_PORT, &GPIO_InitStruct);
    HAL_GPIO_WritePin(BLUENRG_CS_PORT, BLUENRG_CS_PIN, GPIO_PIN_SET);

    /* RST pin */
    GPIO_InitStruct.Pin = BLUENRG_RST_PIN;
    HAL_GPIO_Init(BLUENRG_RST_PORT, &GPIO_InitStruct);

    /* IRQ pin */
    GPIO_InitStruct.Pin = BLUENRG_IRQ_PIN;
    GPIO_InitStruct.Mode = GPIO_MODE_IT_RISING;
    GPIO_InitStruct.Pull = GPIO_PULLDOWN;
    HAL_GPIO_Init(BLUENRG_IRQ_PORT, &GPIO_InitStruct);

    /* Reset the BlueNRG module */
    HAL_GPIO_WritePin(BLUENRG_RST_PORT, BLUENRG_RST_PIN, GPIO_PIN_RESET);
    HAL_Delay(10);
    HAL_GPIO_WritePin(BLUENRG_RST_PORT, BLUENRG_RST_PIN, GPIO_PIN_SET);
    HAL_Delay(100);

    /* Initialize HCI transport layer (SPI) */
    hci_init(NULL, NULL);

    /* Wait for BlueNRG to be ready */
    HAL_Delay(500);

    /* Get BlueNRG firmware version to verify communication */
    uint8_t hwVersion, fwVersion;
    if (getBlueNRGVersion(&hwVersion, &fwVersion) != BLE_STATUS_SUCCESS) {
        return false;
    }

    /* Reset the BlueNRG to ensure clean state */
    if (aci_hal_reset() != BLE_STATUS_SUCCESS) {
        return false;
    }

    HAL_Delay(200);

    /* Initialize GATT layer */
    if (aci_gatt_init() != BLE_STATUS_SUCCESS) {
        return false;
    }

    /* Initialize GAP layer */
    uint16_t service_handle, dev_name_char_handle, appearance_char_handle;
    if (aci_gap_init_IDB05A1(GAP_PERIPHERAL_ROLE_IDB05A1,
                              0,
                              strlen(BLE_DEVICE_NAME),
                              &service_handle,
                              &dev_name_char_handle,
                              &appearance_char_handle) != BLE_STATUS_SUCCESS) {
        return false;
    }

    return true;
}

static bool ble_configure_gap(void)
{
    const char *name = BLE_DEVICE_NAME;

    /* Set device name */
    if (aci_gatt_update_char_value(0x0001, 0x0006, 0,
                                    strlen(name),
                                    (uint8_t *)name) != BLE_STATUS_SUCCESS) {
        return false;
    }

    /* Set authentication requirements - no bonding, no MITM */
    if (aci_gap_set_auth_requirement(MITM_PROTECTION_NOT_REQUIRED,
                                      OOB_AUTH_DATA_ABSENT,
                                      NULL,
                                      7,  /* min encryption key size */
                                      16, /* max encryption key size */
                                      USE_FIXED_PIN_FOR_PAIRING,
                                      123456,
                                      BONDING) != BLE_STATUS_SUCCESS) {
        return false;
    }

    /* Set TX power level */
    if (aci_hal_set_tx_power_level(1, 4) != BLE_STATUS_SUCCESS) {
        return false;
    }

    return true;
}

static bool ble_add_ota_service(void)
{
    tBleStatus ret;

    /* Add OTA Service */
    ret = aci_gatt_add_serv(UUID_TYPE_128,
                             ota_service_uuid,
                             PRIMARY_SERVICE,
                             20,     /* Max attribute records */
                             &ota_service_handle);
    if (ret != BLE_STATUS_SUCCESS) return false;

    /* Add Control characteristic (Write) */
    ret = aci_gatt_add_char(ota_service_handle,
                             UUID_TYPE_128,
                             ota_control_char_uuid,
                             20,     /* Max value length */
                             CHAR_PROP_WRITE,
                             ATTR_PERMISSION_NONE,
                             GATT_NOTIFY_ATTRIBUTE_WRITE,
                             16,     /* Encryption key size */
                             1,      /* Variable length */
                             &ota_control_char_handle);
    if (ret != BLE_STATUS_SUCCESS) return false;

    /* Add Data characteristic (Write Without Response) */
    ret = aci_gatt_add_char(ota_service_handle,
                             UUID_TYPE_128,
                             ota_data_char_uuid,
                             OTA_CHUNK_SIZE,
                             CHAR_PROP_WRITE_WITHOUT_RESP,
                             ATTR_PERMISSION_NONE,
                             GATT_NOTIFY_ATTRIBUTE_WRITE,
                             16,
                             1,
                             &ota_data_char_handle);
    if (ret != BLE_STATUS_SUCCESS) return false;

    /* Add Status characteristic (Notify) */
    ret = aci_gatt_add_char(ota_service_handle,
                             UUID_TYPE_128,
                             ota_status_char_uuid,
                             20,
                             CHAR_PROP_NOTIFY | CHAR_PROP_READ,
                             ATTR_PERMISSION_NONE,
                             GATT_NOTIFY_READ_REQ_AND_WAIT_FOR_APPL_RESP,
                             16,
                             1,
                             &ota_status_char_handle);
    if (ret != BLE_STATUS_SUCCESS) return false;

    /* Add Version characteristic (Read) */
    ret = aci_gatt_add_char(ota_service_handle,
                             UUID_TYPE_128,
                             ota_version_char_uuid,
                             12,     /* 3 x uint32_t */
                             CHAR_PROP_READ,
                             ATTR_PERMISSION_NONE,
                             GATT_NOTIFY_READ_REQ_AND_WAIT_FOR_APPL_RESP,
                             16,
                             0,
                             &ota_version_char_handle);
    if (ret != BLE_STATUS_SUCCESS) return false;

    /* Set initial version value */
    uint32_t version[3] = {0, 0, 0};
    bootloader_get_fw_version(&version[0], &version[1], &version[2]);
    aci_gatt_update_char_value(ota_service_handle,
                                ota_version_char_handle,
                                0, 12, (uint8_t *)version);

    return true;
}

static bool ble_start_advertising(void)
{
    const char *name = BLE_DEVICE_NAME;
    uint8_t name_len = strlen(name);

    /* Build advertising data */
    /* Flags: BR/EDR Not Supported, LE General Discoverable */
    uint8_t adv_data[] = {
        0x02, AD_TYPE_FLAGS, FLAG_BIT_LE_GENERAL_DISCOVERABLE_MODE | FLAG_BIT_BR_EDR_NOT_SUPPORTED,
        (uint8_t)(name_len + 1), AD_TYPE_COMPLETE_LOCAL_NAME
    };

    /* Set discoverable */
    tBleStatus ret = aci_gap_set_discoverable(
        ADV_IND,                    /* Advertising type */
        0x20, 0x30,                 /* Adv interval min/max (20ms-30ms) */
        PUBLIC_ADDR,                /* Own address type */
        NO_WHITE_LIST_USE,          /* Filter policy */
        name_len,                   /* Local name length */
        (const char *)name,         /* Local name */
        0, NULL,                    /* Service UUID list */
        BLE_CONN_INTERVAL_MIN,
        BLE_CONN_INTERVAL_MAX
    );

    return (ret == BLE_STATUS_SUCCESS);
}

static void ble_handle_control_write(const uint8_t *data, uint8_t length)
{
    if (length < 1) return;

    uint8_t command = data[0];

    switch (command) {
    case OTA_CMD_START_UPDATE:
        if (length >= 15) {
            ota_start_params_t params;
            memcpy(&params.total_size, &data[1], 4);
            memcpy(&params.expected_crc32, &data[5], 4);
            memcpy(&params.version_major, &data[9], 2);
            memcpy(&params.version_minor, &data[11], 2);
            memcpy(&params.version_patch, &data[13], 2);

            if (ota_start_transfer(&params)) {
                ble_send_status(OTA_STATUS_READY);
            } else {
                ble_send_status(ota_ctx.error_code);
            }
        }
        break;

    case OTA_CMD_STOP_UPDATE:
        ota_ctx.state = OTA_STATE_WAITING_FOR_START;
        ble_send_status(OTA_STATUS_IDLE);
        break;

    case OTA_CMD_VERIFY:
        if (ota_ctx.state == OTA_STATE_RECEIVING &&
            ota_ctx.received_size == ota_ctx.total_size) {
            ota_ctx.state = OTA_STATE_VERIFYING;
            ble_send_status(OTA_STATUS_VERIFYING);

            if (ota_verify_firmware()) {
                ota_finalize();
                ota_ctx.state = OTA_STATE_COMPLETE;
                ble_send_status(OTA_STATUS_SUCCESS);
            } else {
                ota_ctx.state = OTA_STATE_ERROR;
                ble_send_status(OTA_STATUS_ERROR_CRC);
            }
        }
        break;

    case OTA_CMD_RESET:
        HAL_Delay(100);
        bootloader_system_reset();
        break;

    case OTA_CMD_GET_INFO: {
        /* Send back current version and bootloader info */
        uint32_t version[3] = {0, 0, 0};
        bootloader_get_fw_version(&version[0], &version[1], &version[2]);
        aci_gatt_update_char_value(ota_service_handle,
                                    ota_version_char_handle,
                                    0, 12, (uint8_t *)version);
        ble_send_status(ota_ctx.state == OTA_STATE_RECEIVING ?
                        OTA_STATUS_RECEIVING : OTA_STATUS_IDLE);
        break;
    }

    default:
        break;
    }
}

static void ble_handle_data_write(const uint8_t *data, uint16_t length)
{
    if (ota_ctx.state != OTA_STATE_RECEIVING) {
        return;
    }

    if (length < 5) return;  /* Minimum: 4 bytes sequence + 1 byte data */

    /* Extract sequence number */
    uint32_t sequence;
    memcpy(&sequence, data, 4);

    /* Process data chunk */
    if (!ota_process_data_chunk(sequence, &data[4], length - 4)) {
        ble_send_status(ota_ctx.error_code);
    }

    /* Send progress notification every 5% */
    static uint8_t last_progress = 0;
    uint8_t progress = ble_ota_get_progress();
    if (progress >= last_progress + 5 || progress == 100) {
        ble_send_progress(progress);
        last_progress = progress;
    }
}

static void ble_send_status(uint8_t status_code)
{
    uint8_t data[2];
    data[0] = status_code;
    data[1] = ble_ota_get_progress();

    aci_gatt_update_char_value(ota_service_handle,
                                ota_status_char_handle,
                                0, 2, data);
}

static void ble_send_progress(uint8_t progress)
{
    uint8_t data[2];
    data[0] = OTA_STATUS_RECEIVING;
    data[1] = progress;

    aci_gatt_update_char_value(ota_service_handle,
                                ota_status_char_handle,
                                0, 2, data);
}

static bool ota_start_transfer(const ota_start_params_t *params)
{
    /* Validate firmware size */
    if (params->total_size == 0 || params->total_size > APP_MAX_SIZE) {
        ota_ctx.state = OTA_STATE_ERROR;
        ota_ctx.error_code = OTA_STATUS_ERROR_SIZE;
        return false;
    }

    /* Store transfer parameters */
    ota_ctx.total_size = params->total_size;
    ota_ctx.expected_crc32 = params->expected_crc32;
    ota_ctx.version_major = params->version_major;
    ota_ctx.version_minor = params->version_minor;
    ota_ctx.version_patch = params->version_patch;
    ota_ctx.received_size = 0;
    ota_ctx.next_sequence = 0;

    /* Initialize running CRC */
    running_crc = crc32_init();

    /* Erase application flash sectors */
    ota_ctx.state = OTA_STATE_ERASING;

    /* Calculate how many sectors we need to erase */
    uint32_t sectors_needed = APP_FIRST_FLASH_SECTOR;
    uint32_t addr = APP_START_ADDRESS;
    while (addr < APP_START_ADDRESS + params->total_size &&
           sectors_needed <= APP_LAST_FLASH_SECTOR) {
        sectors_needed++;
        /* Advance to next sector boundary */
        if (sectors_needed <= 4) {
            addr += (sectors_needed == 4) ? 0x10000 : 0x4000;
        } else {
            addr += 0x20000;
        }
    }

    if (!flash_erase_sectors(APP_FIRST_FLASH_SECTOR,
                              sectors_needed > APP_LAST_FLASH_SECTOR ?
                              APP_LAST_FLASH_SECTOR : sectors_needed)) {
        ota_ctx.state = OTA_STATE_ERROR;
        ota_ctx.error_code = OTA_STATUS_ERROR_FLASH;
        return false;
    }

    /* Ready to receive data */
    ota_ctx.state = OTA_STATE_RECEIVING;
    return true;
}

static bool ota_process_data_chunk(uint32_t sequence, const uint8_t *data, uint16_t length)
{
    /* Verify sequence number */
    if (sequence != ota_ctx.next_sequence) {
        ota_ctx.error_code = OTA_STATUS_ERROR_SEQUENCE;
        /* Don't set error state - allow retry */
        return false;
    }

    /* Check that we won't exceed total size */
    if (ota_ctx.received_size + length > ota_ctx.total_size) {
        length = ota_ctx.total_size - ota_ctx.received_size;
    }

    /* Calculate write address */
    uint32_t write_address = APP_START_ADDRESS + ota_ctx.received_size;

    /* Write data to flash */
    if (!flash_unlock()) {
        ota_ctx.error_code = OTA_STATUS_ERROR_FLASH;
        return false;
    }

    if (!flash_write(write_address, data, length)) {
        flash_lock();
        ota_ctx.error_code = OTA_STATUS_ERROR_FLASH;
        return false;
    }

    flash_lock();

    /* Verify what was written by reading it back */
    uint8_t verify_buf[OTA_CHUNK_SIZE];
    flash_read(write_address, verify_buf, length);
    if (memcmp(data, verify_buf, length) != 0) {
        ota_ctx.error_code = OTA_STATUS_ERROR_FLASH;
        return false;
    }

    /* Update running CRC */
    running_crc = crc32_update(running_crc, data, length);

    /* Update counters */
    ota_ctx.received_size += length;
    ota_ctx.next_sequence++;

    return true;
}

static bool ota_verify_firmware(void)
{
    /* Finalize the running CRC */
    uint32_t calculated_crc = crc32_finalize(running_crc);

    /* Compare with expected CRC */
    return (calculated_crc == ota_ctx.expected_crc32);
}

static void ota_finalize(void)
{
    /* Write metadata to flash */
    app_metadata_t metadata;
    memset(&metadata, 0xFF, sizeof(metadata));

    metadata.app_valid = APP_VALID_MAGIC;
    metadata.app_size = ota_ctx.total_size;
    metadata.app_crc32 = ota_ctx.expected_crc32;
    metadata.fw_version_major = ota_ctx.version_major;
    metadata.fw_version_minor = ota_ctx.version_minor;
    metadata.fw_version_patch = ota_ctx.version_patch;
    metadata.update_requested = 0;

    /* Erase metadata sector */
    flash_erase_sector(METADATA_FLASH_SECTOR);

    /* Write metadata */
    flash_unlock();
    flash_write(METADATA_START_ADDRESS, (uint8_t *)&metadata, sizeof(metadata));
    flash_lock();
}
