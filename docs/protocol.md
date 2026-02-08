# BLE OTA Update Protocol

## Overview

This document describes the Bluetooth Low Energy (BLE) Over-The-Air (OTA) firmware update protocol used between the mobile app and the STM32 bootloader running with a BlueNRG-M0A module.

## BLE Service Definition

### OTA Service

| Item | UUID |
|------|------|
| **Service** | `0000fe20-cc7a-482a-984a-7f2ed5b3e58f` |
| Control Characteristic | `0000fe22-cc7a-482a-984a-7f2ed5b3e58f` |
| Data Characteristic | `0000fe24-cc7a-482a-984a-7f2ed5b3e58f` |
| Status Characteristic | `0000fe26-cc7a-482a-984a-7f2ed5b3e58f` |
| Version Characteristic | `0000fe28-cc7a-482a-984a-7f2ed5b3e58f` |

### Characteristic Properties

| Characteristic | Properties | Description |
|---|---|---|
| Control | Write | Receives commands from mobile app |
| Data | Write Without Response | Receives firmware data chunks |
| Status | Notify, Read | Sends status/progress to mobile app |
| Version | Read | Current firmware version (3x uint32) |

## Protocol Flow

```
Mobile App                          STM32 Bootloader
    |                                      |
    |--- Connect -------------------------→|
    |                                      |
    |--- Discover Services ---------------→|
    |←-- OTA Service Found ---------------|
    |                                      |
    |--- Subscribe to Status Notify ------→|
    |                                      |
    |--- Read Version Characteristic -----→|
    |←-- [major, minor, patch] -----------|
    |                                      |
    |--- Write Control: START_UPDATE -----→|
    |    [cmd, size, crc32, ver]           |
    |                                      |
    |    (Device erases flash sectors)     |
    |                                      |
    |←-- Status Notify: READY ------------|
    |                                      |
    |--- Write Data: Chunk 0 ------------→|
    |--- Write Data: Chunk 1 ------------→|
    |--- Write Data: Chunk 2 ------------→|
    |    ...                               |
    |←-- Status Notify: progress ---------|  (every ~5%)
    |    ...                               |
    |--- Write Data: Chunk N (last) -----→|
    |                                      |
    |--- Write Control: VERIFY -----------→|
    |                                      |
    |    (Device verifies CRC32)           |
    |                                      |
    |←-- Status Notify: SUCCESS ----------|
    |                                      |
    |--- Write Control: RESET ------------→|
    |                                      |
    |    (Device resets, boots new app)     |
    |                                      |
```

## Command Packets

### START_UPDATE (Control Write)

Initiates a firmware update. Device will erase flash sectors.

| Offset | Size | Type | Description |
|--------|------|------|-------------|
| 0 | 1 | uint8 | Command: `0x01` |
| 1 | 4 | uint32_le | Total firmware size in bytes |
| 5 | 4 | uint32_le | Firmware CRC32 checksum |
| 9 | 2 | uint16_le | Version major |
| 11 | 2 | uint16_le | Version minor |
| 13 | 2 | uint16_le | Version patch |

**Total: 15 bytes**

### STOP_UPDATE (Control Write)

Cancels an ongoing update.

| Offset | Size | Type | Description |
|--------|------|------|-------------|
| 0 | 1 | uint8 | Command: `0x02` |

### VERIFY (Control Write)

Requests CRC32 verification after all data has been sent.

| Offset | Size | Type | Description |
|--------|------|------|-------------|
| 0 | 1 | uint8 | Command: `0x03` |

### RESET (Control Write)

Requests device reset (to boot into new firmware).

| Offset | Size | Type | Description |
|--------|------|------|-------------|
| 0 | 1 | uint8 | Command: `0x04` |

### GET_INFO (Control Write)

Requests device to refresh version characteristic.

| Offset | Size | Type | Description |
|--------|------|------|-------------|
| 0 | 1 | uint8 | Command: `0x05` |

## Data Packets

### Firmware Data (Data Write Without Response)

Each data packet contains a sequence number followed by firmware data.

| Offset | Size | Type | Description |
|--------|------|------|-------------|
| 0 | 4 | uint32_le | Packet sequence number (0, 1, 2, ...) |
| 4 | N | bytes | Firmware data (up to 236 bytes) |

**Maximum packet size: 240 bytes** (4 header + 236 payload)

The sequence number starts at 0 and increments by 1 for each packet.
The last packet may contain fewer than 236 bytes of data.

## Status Notifications

### Status Packet (Status Notify)

| Offset | Size | Type | Description |
|--------|------|------|-------------|
| 0 | 1 | uint8 | Status code |
| 1 | 1 | uint8 | Progress percentage (0-100) |

### Status Codes

| Code | Name | Description |
|------|------|-------------|
| 0x00 | IDLE | No update in progress |
| 0x01 | READY | Flash erased, ready to receive data |
| 0x02 | RECEIVING | Receiving firmware data |
| 0x03 | VERIFYING | Verifying CRC32 |
| 0x04 | SUCCESS | Update complete and verified |
| 0x10 | ERROR_CRC | CRC32 verification failed |
| 0x11 | ERROR_SIZE | Firmware too large |
| 0x12 | ERROR_FLASH | Flash write/erase error |
| 0x13 | ERROR_SEQUENCE | Packet out of sequence |
| 0x14 | ERROR_TIMEOUT | Transfer timed out |
| 0x1F | ERROR_UNKNOWN | Unknown error |

## CRC32 Algorithm

Both sides use standard IEEE 802.3 CRC32 (polynomial `0xEDB88320` reflected).
This is the same CRC32 used by:
- zlib
- Python `binascii.crc32()`
- Java `java.util.zip.CRC32`

The CRC32 is calculated over the raw firmware binary data.

## Flash Memory Layout

```
0x08000000 ┌─────────────────────────┐
           │   Bootloader (64 KB)    │  Sectors 0-3
           │   - Vector table        │
           │   - BLE OTA code        │
0x08010000 ├─────────────────────────┤
           │   Metadata (64 KB)      │  Sector 4
           │   - App valid flag      │
           │   - App size            │
           │   - App CRC32           │
           │   - Firmware version    │
           │   - Update request flag │
0x08020000 ├─────────────────────────┤
           │   Application           │  Sectors 5-11
           │   (up to 896 KB)        │
           │   - App vector table    │
           │   - App code            │
0x08100000 └─────────────────────────┘
```

## Metadata Structure

Stored at address `0x08010000`:

| Offset | Size | Type | Description |
|--------|------|------|-------------|
| 0 | 4 | uint32 | App valid magic (`0xDEADBEEF`) |
| 4 | 4 | uint32 | App size in bytes |
| 8 | 4 | uint32 | App CRC32 |
| 12 | 4 | uint32 | Version major |
| 16 | 4 | uint32 | Version minor |
| 20 | 4 | uint32 | Version patch |
| 24 | 4 | uint32 | Update request flag (`0xA5A5A5A5`) |
| 28 | 36 | - | Reserved |

## Error Handling

### Sequence Error Recovery
If the device reports a sequence error, the mobile app should resend the last packet. The device does not advance its expected sequence number on a sequence error, allowing retry.

### Transfer Timeout
The device has a configurable timeout (default 30 seconds). If no data is received within this period during an active transfer, the device will abort and either boot the previous firmware (if valid) or restart in OTA mode.

### CRC Mismatch
If the CRC32 verification fails after all data is transferred, the mobile app should restart the entire transfer from the beginning.

## BLE Connection Parameters

For optimal transfer speed:
- **Connection Interval**: 7.5ms - 20ms
- **MTU**: Request 247 bytes (gives 244 bytes ATT payload)
- **Slave Latency**: 0
- **Supervision Timeout**: 4 seconds
