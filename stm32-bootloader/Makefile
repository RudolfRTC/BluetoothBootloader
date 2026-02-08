##############################################################################
# Makefile for STM32 BLE OTA Bootloader
#
# Prerequisites:
#   - arm-none-eabi-gcc toolchain
#   - STM32F4 HAL drivers (STM32CubeF4)
#   - BlueNRG-M0A SDK (X-CUBE-BLE1)
#
# Adjust the paths below to match your installation.
##############################################################################

# Project name
TARGET = stm32_ble_bootloader

# Build directory
BUILD_DIR = build

# Toolchain
PREFIX = arm-none-eabi-
CC = $(PREFIX)gcc
AS = $(PREFIX)gcc -x assembler-with-cpp
CP = $(PREFIX)objcopy
SZ = $(PREFIX)size
HEX = $(CP) -O ihex
BIN = $(CP) -O binary -S

#############################################################################
# PATHS - ADJUST THESE FOR YOUR SETUP
#############################################################################

# STM32CubeF4 HAL path
# Download from: https://github.com/STMicroelectronics/STM32CubeF4
STM32CUBE_PATH = ../Drivers

# BlueNRG-M0A SDK path
# Download X-CUBE-BLE1 from: https://www.st.com/en/embedded-software/x-cube-ble1.html
BLUENRG_PATH = ../Middlewares/ST/BlueNRG-M0

# CMSIS path (included in STM32CubeF4)
CMSIS_PATH = $(STM32CUBE_PATH)/CMSIS

#############################################################################
# SOURCE FILES
#############################################################################

# Bootloader sources
C_SOURCES = \
    Src/main.c \
    Src/bootloader.c \
    Src/flash_driver.c \
    Src/ble_ota.c \
    Src/crc32.c

# HAL sources (add only what's needed)
C_SOURCES += \
    $(STM32CUBE_PATH)/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal.c \
    $(STM32CUBE_PATH)/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_cortex.c \
    $(STM32CUBE_PATH)/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_rcc.c \
    $(STM32CUBE_PATH)/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_rcc_ex.c \
    $(STM32CUBE_PATH)/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_gpio.c \
    $(STM32CUBE_PATH)/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_flash.c \
    $(STM32CUBE_PATH)/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_flash_ex.c \
    $(STM32CUBE_PATH)/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_spi.c \
    $(STM32CUBE_PATH)/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_pwr.c \
    $(STM32CUBE_PATH)/STM32F4xx_HAL_Driver/Src/stm32f4xx_hal_pwr_ex.c

# BlueNRG sources (add the files from the SDK)
C_SOURCES += \
    $(BLUENRG_PATH)/hci/hci_tl_patterns/Basic/hci_tl.c \
    $(BLUENRG_PATH)/utils/ble_list.c \
    $(BLUENRG_PATH)/hci/controller/bluenrg_utils.c

# Startup file
ASM_SOURCES = \
    startup_stm32f407xx.s

#############################################################################
# INCLUDE PATHS
#############################################################################

C_INCLUDES = \
    -IInc \
    -I$(STM32CUBE_PATH)/STM32F4xx_HAL_Driver/Inc \
    -I$(STM32CUBE_PATH)/STM32F4xx_HAL_Driver/Inc/Legacy \
    -I$(CMSIS_PATH)/Device/ST/STM32F4xx/Include \
    -I$(CMSIS_PATH)/Include \
    -I$(BLUENRG_PATH)/includes

#############################################################################
# COMPILER FLAGS
#############################################################################

# MCU flags
CPU = -mcpu=cortex-m4
FPU = -mfpu=fpv4-sp-d16
FLOAT-ABI = -mfloat-abi=hard
MCU = $(CPU) -mthumb $(FPU) $(FLOAT-ABI)

# C flags
CFLAGS = $(MCU) $(C_INCLUDES) -DUSE_HAL_DRIVER -DSTM32F407xx
CFLAGS += -Wall -fdata-sections -ffunction-sections
CFLAGS += -Os    # Optimize for size (important for bootloader)

# Debug build
ifdef DEBUG
CFLAGS += -g -gdwarf-2
endif

# Linker script
LDSCRIPT = STM32F407VGTx_BOOTLOADER.ld

# Linker flags
LDFLAGS = $(MCU) -specs=nano.specs -T$(LDSCRIPT)
LDFLAGS += -Wl,--gc-sections -lc -lm -lnosys
LDFLAGS += -Wl,-Map=$(BUILD_DIR)/$(TARGET).map,--cref

#############################################################################
# BUILD RULES
#############################################################################

# Default target
all: $(BUILD_DIR)/$(TARGET).elf $(BUILD_DIR)/$(TARGET).hex $(BUILD_DIR)/$(TARGET).bin
	$(SZ) $(BUILD_DIR)/$(TARGET).elf

# Object files
OBJECTS = $(addprefix $(BUILD_DIR)/,$(notdir $(C_SOURCES:.c=.o)))
vpath %.c $(sort $(dir $(C_SOURCES)))

OBJECTS += $(addprefix $(BUILD_DIR)/,$(notdir $(ASM_SOURCES:.s=.o)))
vpath %.s $(sort $(dir $(ASM_SOURCES)))

$(BUILD_DIR)/%.o: %.c Makefile | $(BUILD_DIR)
	$(CC) -c $(CFLAGS) -Wa,-a,-ad,-alms=$(BUILD_DIR)/$(notdir $(<:.c=.lst)) $< -o $@

$(BUILD_DIR)/%.o: %.s Makefile | $(BUILD_DIR)
	$(AS) -c $(CFLAGS) $< -o $@

$(BUILD_DIR)/$(TARGET).elf: $(OBJECTS) Makefile
	$(CC) $(OBJECTS) $(LDFLAGS) -o $@

$(BUILD_DIR)/%.hex: $(BUILD_DIR)/%.elf | $(BUILD_DIR)
	$(HEX) $< $@

$(BUILD_DIR)/%.bin: $(BUILD_DIR)/%.elf | $(BUILD_DIR)
	$(BIN) $< $@

$(BUILD_DIR):
	mkdir -p $@

# Clean
clean:
	rm -rf $(BUILD_DIR)

# Flash bootloader using OpenOCD
flash: $(BUILD_DIR)/$(TARGET).bin
	openocd -f interface/stlink.cfg -f target/stm32f4x.cfg \
		-c "program $(BUILD_DIR)/$(TARGET).bin 0x08000000 verify reset exit"

# Flash bootloader using ST-Link
flash-stlink: $(BUILD_DIR)/$(TARGET).bin
	st-flash write $(BUILD_DIR)/$(TARGET).bin 0x08000000

.PHONY: all clean flash flash-stlink
