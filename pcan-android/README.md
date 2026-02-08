# PCAN View for Android

Native Android CAN bus analyzer application for **PEAK PCAN-USB** adapters. Connect via USB OTG and monitor/send CAN bus messages - similar to BusMaster or PCAN-View on desktop.

## Features

- **USB Host Mode** - connects to PCAN-USB adapters via USB OTG cable
- **CAN Trace View** - real-time scrolling message list with timestamp, ID, DLC, data
- **Send Messages** - transmit standard (11-bit) and extended (29-bit) CAN frames
- **Bitrate Selection** - 5 kbit/s to 1 Mbit/s
- **ID Filtering** - filter trace by CAN ID
- **Auto-scroll** - automatically scroll to newest messages
- **TX/RX Color Coding** - blue for transmitted, green for received

## Supported Hardware

| Device | VID | PID |
|--------|-----|-----|
| PCAN-USB | 0x0C72 | 0x000C |
| PCAN-USB FD | 0x0C72 | 0x000D |
| PCAN-USB Pro | 0x0C72 | 0x000E |
| PCAN-USB Pro FD | 0x0C72 | 0x0010 |

## Requirements

- Android 5.0+ (API 21)
- USB OTG support on device
- PEAK PCAN-USB adapter

## Build

```bash
cd pcan-android
./gradlew assembleDebug
```

APK will be in `app/build/outputs/apk/debug/`.

## Project Structure

```
pcan-android/
  app/src/main/java/com/pcanview/
    driver/
      PcanUsbDriver.java   - USB host driver for PCAN-USB protocol
      PcanConstants.java    - Protocol constants, bitrate tables
      CanMessage.java       - CAN message data model
    adapter/
      CanMessageAdapter.java - RecyclerView adapter for trace display
    util/
      HexUtils.java         - Hex string parsing utilities
    MainActivity.java       - Main UI controller
```

## Usage

1. Connect PCAN-USB adapter to Android phone via USB OTG cable
2. App auto-launches (or open manually and tap **Connect**)
3. Select bitrate and tap **Bus ON**
4. View incoming CAN messages in the trace
5. Enter CAN ID and data bytes in hex to send messages
