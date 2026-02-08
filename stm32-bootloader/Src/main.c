/**
 * @file main.c
 * @brief STM32 BLE OTA Bootloader - Entry Point
 *
 * This bootloader enables over-the-air firmware updates for STM32
 * microcontrollers using the BlueNRG-M0A Bluetooth Low Energy module.
 *
 * Boot Sequence:
 * 1. Initialize HAL and system clock
 * 2. Check if update mode is forced (boot pin held low)
 * 3. Check if application requested an update (flag in metadata)
 * 4. Validate existing application (CRC check)
 * 5. If valid app exists and no update requested -> jump to app
 * 6. Otherwise -> enter OTA update mode via BLE
 */

#include "main.h"
#include "bootloader.h"

int main(void)
{
    /* Initialize HAL (flash prefetch, systick, NVIC) */
    HAL_Init();

    /* Configure system clock */
    SystemClock_Config();

    /* Run the bootloader state machine */
    bootloader_run();

    /* Should never reach here */
    while (1) {
        /* If we somehow get here, reset */
        NVIC_SystemReset();
    }
}

/**
 * @brief System Clock Configuration
 *
 * Configure for 168 MHz using HSE (8 MHz external crystal).
 * Adjust PLL values for your specific crystal frequency.
 */
void SystemClock_Config(void)
{
    RCC_OscInitTypeDef RCC_OscInitStruct = {0};
    RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

    /* Configure voltage regulator */
    __HAL_RCC_PWR_CLK_ENABLE();
    __HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);

    /* Configure HSE and PLL */
    RCC_OscInitStruct.OscillatorType = RCC_OSCILLATORTYPE_HSE;
    RCC_OscInitStruct.HSEState = RCC_HSE_ON;
    RCC_OscInitStruct.PLL.PLLState = RCC_PLL_ON;
    RCC_OscInitStruct.PLL.PLLSource = RCC_PLLSOURCE_HSE;
    RCC_OscInitStruct.PLL.PLLM = 8;    /* Adjust for your crystal */
    RCC_OscInitStruct.PLL.PLLN = 336;
    RCC_OscInitStruct.PLL.PLLP = RCC_PLLP_DIV2;
    RCC_OscInitStruct.PLL.PLLQ = 7;

    if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK) {
        Error_Handler();
    }

    /* Configure bus clocks */
    RCC_ClkInitStruct.ClockType = RCC_CLOCKTYPE_HCLK | RCC_CLOCKTYPE_SYSCLK
                                | RCC_CLOCKTYPE_PCLK1 | RCC_CLOCKTYPE_PCLK2;
    RCC_ClkInitStruct.SYSCLKSource = RCC_SYSCLKSOURCE_PLLCLK;
    RCC_ClkInitStruct.AHBCLKDivider = RCC_SYSCLK_DIV1;
    RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV4;
    RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV2;

    if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_5) != HAL_OK) {
        Error_Handler();
    }
}

/**
 * @brief Error Handler - blink LED rapidly to indicate error
 */
void Error_Handler(void)
{
    STATUS_LED_CLK_ENABLE();

    GPIO_InitTypeDef GPIO_InitStruct = {0};
    GPIO_InitStruct.Pin = STATUS_LED_PIN;
    GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Pull = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(STATUS_LED_PORT, &GPIO_InitStruct);

    while (1) {
        HAL_GPIO_TogglePin(STATUS_LED_PORT, STATUS_LED_PIN);
        HAL_Delay(100);
    }
}

/**
 * @brief SysTick Handler
 */
void SysTick_Handler(void)
{
    HAL_IncTick();
}
