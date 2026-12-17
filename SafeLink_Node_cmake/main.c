/**
  ******************************************************************************
  * file           : main.c
  * brief          : Main program body
  *                  Calls target system initialization then loop in main.
  ******************************************************************************
  *
  * Copyright (c) 2025 STMicroelectronics.
  * All rights reserved.
  *
  * This software is licensed under terms that can be found in the LICENSE file
  * in the root directory of this software component.
  * If no LICENSE file comes with this software, it is provided AS-IS.
  *
  ******************************************************************************
  */
/* Includes ------------------------------------------------------------------*/
#include "main.h"
#include <stdbool.h>
#include "mx_gpio_default.h"
#include "stm32c5xx_drivers/hal/stm32c5xx_hal_gpio.h"
#include "stm32c5xx_hal_exti.h"
#include "mx_usart2.h"
#include "stm32c5xx_hal_uart.h"
/* Private typedef -----------------------------------------------------------*/
/* Private define ------------------------------------------------------------*/
/* Private macro -------------------------------------------------------------*/
/* Private variables ---------------------------------------------------------*/
/* Private functions prototype -----------------------------------------------*/

/**
  * brief:  The application entry point.
  * retval: none but we specify int to comply with C99 standard
  */
static volatile uint8_t emergency_flag = 0;
static bool log_sent = false;

static void Emergency_stop_callback(hal_exti_handle_t *hexti, hal_exti_trigger_t trigger)
{
  (void)hexti;
  (void)trigger;
  emergency_flag = 1;
  HAL_GPIO_WritePin(PA10_PORT, PA10_PIN, HAL_GPIO_PIN_RESET);
  HAL_GPIO_WritePin(PA5_PORT, PA5_PIN, HAL_GPIO_PIN_RESET);
  HAL_GPIO_WritePin(PA6_PORT, PA6_PIN, HAL_GPIO_PIN_SET);
  HAL_GPIO_WritePin(PA7_PORT, PA7_PIN, HAL_GPIO_PIN_RESET);
  HAL_GPIO_WritePin(PA8_PORT, PA8_PIN, HAL_GPIO_PIN_SET);
}

int main(void)
{
  /** System Init: this code placed in targets folder initializes your system.
    * It calls the initialization (and sets the initial configuration) of the peripherals.
    * You can use STM32CubeMX to generate and call this code or not in this project.
    * It also contains the HAL initialization and the initial clock configuration.
    */
  if (mx_system_init() != SYSTEM_OK)
  {
    return (-1);
  }
  else
  {
    /*
      * You can start your application code here
      */
    hal_exti_handle_t *hexti13 = mx_gpio_default_exti13_gethandle();
    hal_exti_handle_t *hexti0 = mx_gpio_default_exti0_gethandle();
    uint8_t rx_data;

    HAL_EXTI_Disable(hexti13);
    HAL_EXTI_Disable(hexti0);

    if(HAL_EXTI_RegisterTriggerCallback(hexti13, Emergency_stop_callback) != HAL_OK)
    {
      return -1;
    }

    if(HAL_EXTI_RegisterTriggerCallback(hexti0, Emergency_stop_callback) != HAL_OK)
    {
      return -1;
    }

    HAL_GPIO_WritePin(PA10_PORT, PA10_PIN, HAL_GPIO_PIN_SET);
    HAL_GPIO_WritePin(PA5_PORT, PA5_PIN, HAL_GPIO_PIN_SET);
    HAL_GPIO_WritePin(PA6_PORT, PA6_PIN, HAL_GPIO_PIN_RESET);
    HAL_GPIO_WritePin(PA7_PORT, PA7_PIN, HAL_GPIO_PIN_SET);
    HAL_GPIO_WritePin(PA8_PORT, PA8_PIN, HAL_GPIO_PIN_RESET);
    HAL_EXTI_Enable(hexti13, HAL_EXTI_MODE_INTERRUPT);
    HAL_EXTI_Enable(hexti0, HAL_EXTI_MODE_INTERRUPT);

    const char msg[] = "[INIT] System initialized\r\n";

    HAL_UART_Transmit(mx_usart2_uart_gethandle(), msg, sizeof(msg) - 1, 100);
    while (1) {
      const char emrg_msg[] = "[FAULT] Emergency stop detected\r\n";
      const char relayoff_msg[] = "[SAFE] Relay OFF\r\n";
      if (emergency_flag == 1 && !log_sent)
      {
        HAL_UART_Transmit(mx_usart2_uart_gethandle(), emrg_msg, sizeof(emrg_msg) - 1, 100);
        HAL_UART_Transmit(mx_usart2_uart_gethandle(), relayoff_msg, sizeof(relayoff_msg) - 1, 100);
        log_sent = true;
      }

      if (HAL_UART_Receive(mx_usart2_uart_gethandle(), &rx_data, 1, 10) == HAL_OK)
      {
        HAL_UART_Transmit(mx_usart2_uart_gethandle(), &rx_data, 1, 10);
      }
    }
  }
} /* end main */

