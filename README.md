# STM32 Bluetooth OTA Bootloader

Over-the-air (OTA) firmware update system for STM32 microcontrollers using the BlueNRG-M0A Bluetooth Low Energy module, with a cross-platform Flutter mobile app for Android and iOS.

## Architecture

```
┌─────────────────────┐         BLE          ┌─────────────────────┐
│   Mobile App         │◄──────────────────►│   STM32 + BlueNRG    │
│   (Android / iOS)    │    OTA Protocol     │   Bootloader         │
│                      │                     │                      │
│  - Scan for devices  │                     │  - BLE advertising   │
│  - Select .bin file  │                     │  - Receive firmware  │
│  - Transfer firmware │                     │  - Write to flash    │
│  - Verify CRC32      │                     │  - Verify CRC32      │
│  - Reset device      │                     │  - Boot application  │
└─────────────────────┘                     └─────────────────────┘
```

## Project Structure

```
BluetoothBootloader/
├── stm32-bootloader/              # STM32 bootloader firmware (C)
│   ├── Inc/                       # Header files
│   │   ├── config.h               # Flash layout, BLE pins, settings
│   │   ├── bootloader.h           # Bootloader logic API
│   │   ├── flash_driver.h         # Flash memory driver API
│   │   ├── ble_ota.h              # BLE OTA service API
│   │   ├── crc32.h                # CRC32 checksum API
│   │   └── main.h                 # Main header
│   ├── Src/                       # Source files
│   │   ├── main.c                 # Entry point, clock config
│   │   ├── bootloader.c           # Boot logic, app validation, jump-to-app
│   │   ├── flash_driver.c         # Flash erase/write/read
│   │   ├── ble_ota.c              # BLE GATT service, OTA state machine
│   │   └── crc32.c                # CRC32 lookup table implementation
│   ├── STM32F407VGTx_BOOTLOADER.ld    # Linker script for bootloader
│   ├── STM32F407VGTx_APPLICATION.ld   # Linker script for user application
│   ├── Makefile                       # Build system
│   └── example_app_ota_trigger.c      # Example: trigger OTA from your app
│
├── mobile-app/                    # Flutter mobile app
│   ├── pubspec.yaml               # Dependencies
│   ├── lib/
│   │   ├── main.dart              # App entry point
│   │   ├── models/
│   │   │   └── firmware_info.dart # Firmware & status data models
│   │   ├── services/
│   │   │   ├── ble_service.dart   # BLE scan & connection management
│   │   │   ├── ota_service.dart   # OTA transfer protocol implementation
│   │   │   └── firmware_utils.dart # CRC32 calc, binary validation
│   │   ├── screens/
│   │   │   ├── scan_screen.dart   # Device scanning screen
│   │   │   ├── device_screen.dart # Device info & OTA entry
│   │   │   └── ota_screen.dart    # Firmware selection & update screen
│   │   └── widgets/
│   │       └── progress_widget.dart # OTA progress visualization
│   ├── android/                   # Android BLE permissions
│   └── ios/                       # iOS BLE permissions (Info.plist)
│
└── docs/
    └── protocol.md                # Detailed BLE OTA protocol specification
```

## Flash Memory Layout (STM32F407VG - 1MB)

```
Address         Size    Content
───────────────────────────────────────
0x08000000      64 KB   Bootloader (this project)
0x08010000      64 KB   Metadata (app validity, version, CRC)
0x08020000      896 KB  Application (your firmware)
```

## How It Works

### Boot Sequence

1. MCU resets and starts executing the bootloader at `0x08000000`
2. Bootloader checks three conditions:
   - **Boot pin** (PB0) held LOW → enter OTA mode
   - **Update flag** set in metadata → enter OTA mode
   - **Application invalid** (bad CRC or missing) → enter OTA mode
3. If application is valid and no update requested → **jump to application**
4. In OTA mode: initialize BlueNRG-M0A, advertise as "STM32OTA", wait for connection

### OTA Update Process

1. Mobile app scans and connects to "STM32OTA" device
2. App discovers the OTA GATT service
3. User selects a `.bin` firmware file
4. App sends START_UPDATE command with file size, CRC32, and version
5. Bootloader erases application flash sectors
6. App sends firmware data in 240-byte chunks via BLE
7. App sends VERIFY command
8. Bootloader verifies CRC32, writes metadata
9. App sends RESET command
10. Device boots into the new firmware

## Setup Guide

### Prerequisites

- **STM32 Development**: arm-none-eabi-gcc, STM32CubeF4 HAL, X-CUBE-BLE1 (BlueNRG SDK)
- **Mobile App**: Flutter SDK 3.0+, Android Studio or Xcode
- **Hardware**: STM32F4xx board + BlueNRG-M0A module (connected via SPI)

### Step 1: Configure Hardware Pins

Edit `stm32-bootloader/Inc/config.h` to match your hardware:

```c
// BlueNRG-M0A SPI pins
#define BLUENRG_SPI                 SPI1
#define BLUENRG_SPI_SCK_PIN         GPIO_PIN_5    // PA5
#define BLUENRG_SPI_MISO_PIN        GPIO_PIN_6    // PA6
#define BLUENRG_SPI_MOSI_PIN        GPIO_PIN_7    // PA7
#define BLUENRG_CS_PIN              GPIO_PIN_0    // PA0
#define BLUENRG_IRQ_PIN             GPIO_PIN_1    // PA1
#define BLUENRG_RST_PIN             GPIO_PIN_2    // PA2

// Boot pin (hold LOW to force bootloader mode)
#define BOOT_PIN                    GPIO_PIN_0    // PB0

// Status LED
#define STATUS_LED_PIN              GPIO_PIN_13   // PD13
```

### Step 2: Build the Bootloader

```bash
cd stm32-bootloader

# Adjust paths in Makefile for your STM32Cube and BlueNRG SDK locations
# Then build:
make clean
make

# Flash to STM32 (using ST-Link):
make flash-stlink
# Or using OpenOCD:
make flash
```

### Step 3: Build Your Application

Your application firmware must use the application linker script:

```bash
# When compiling your application, use:
arm-none-eabi-gcc ... -TSTM32F407VGTx_APPLICATION.ld -o your_app.elf

# Convert to .bin for OTA upload:
arm-none-eabi-objcopy -O binary your_app.elf your_app.bin
```

**Important**: Your application must relocate the vector table early in startup:

```c
// Add this at the very beginning of main() or in SystemInit():
SCB->VTOR = 0x08020000;
```

### Step 4: Build the Mobile App

```bash
cd mobile-app

# Install dependencies
flutter pub get

# Run on Android
flutter run -d android

# Run on iOS
flutter run -d ios

# Build release APK
flutter build apk --release

# Build release iOS
flutter build ios --release
```

### Step 5: Perform OTA Update

1. Flash the bootloader to the STM32 (via ST-Link/SWD - one time only)
2. Open the mobile app on your phone
3. The device appears as "STM32OTA" in the scan list
4. Connect to the device
5. Tap "Start Firmware Update"
6. Select your `.bin` firmware file
7. Set the version number
8. Tap "Start Update" and wait for completion
9. Tap "Reset Device" to boot the new firmware

## Triggering OTA from Your Application

To update firmware when your application is already running, you can trigger
the bootloader's OTA mode programmatically. See `example_app_ota_trigger.c`:

```c
// In your application code:
void start_firmware_update(void) {
    // Write update flag to metadata sector
    // Then reset - bootloader will see the flag and enter OTA mode
    app_request_ota_update();
}
```

## Adapting to Different STM32 Variants

The default configuration targets the STM32F407VG (1MB flash, 128KB RAM).
To adapt for other STM32 variants:

1. **Update `config.h`**: Flash addresses, sector numbers, sizes
2. **Update linker scripts**: Memory regions and sizes
3. **Update `flash_driver.c`**: Sector map in `flash_get_sector()`
4. **Update `Makefile`**: MCU flags, startup file
5. **Update `main.c`**: Clock configuration for your MCU

### Common STM32 Flash Layouts

| MCU | Flash | Sectors | Notes |
|-----|-------|---------|-------|
| STM32F401 | 256-512KB | 0-7 | 16KB x4, 64KB, 128KB x3 |
| STM32F407 | 1MB | 0-11 | 16KB x4, 64KB, 128KB x7 |
| STM32L476 | 1MB | Pages | 2KB pages (simpler erase) |
| STM32F103 | 64-512KB | Pages | 1KB or 2KB pages |

## Hardware Connection

### BlueNRG-M0A to STM32 (SPI)

```
BlueNRG-M0A          STM32
────────────          ─────
SPI_CLK    ────────→  PA5  (SPI1_SCK)
SPI_MISO   ←────────  PA6  (SPI1_MISO)
SPI_MOSI   ────────→  PA7  (SPI1_MOSI)
SPI_CS     ←────────  PA0  (GPIO output)
IRQ        ────────→  PA1  (GPIO input, EXTI)
RESET      ←────────  PA2  (GPIO output)
VDD        ────────→  3.3V
GND        ────────→  GND
```

## Troubleshooting

| Problem | Solution |
|---------|----------|
| Device not visible in scan | Check BlueNRG SPI wiring, ensure bootloader is running |
| Connection fails | Move phone closer, check BlueNRG power supply |
| OTA service not found | Verify bootloader firmware is flashed correctly |
| Flash erase/write error | Check voltage supply (needs >2.7V for flash writes) |
| CRC mismatch | Ensure `.bin` file is not corrupted, try re-transfer |
| App doesn't boot after update | Verify app uses correct linker script (0x08020000) and sets VTOR |
| Boot pin not working | Check PB0 wiring, pin needs external pull-up or uses internal |

## License

MIT License - See individual files for details.
