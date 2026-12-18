#include "app.h"
#include "bsp_gpio.h"
#include "bsp_uart.h"
#include "bsp_exti.h"
#include <stdbool.h>
#include <stdint.h>

static volatile uint8_t emergency_flag = 0;
static bool log_sent = false;

static void emergency_stop_callback(void)
{
    bsp_relay_set(false);
    emergency_flag = 1;

    // HAL_GPIO_WritePin(PA10_PORT, PA10_PIN, HAL_GPIO_PIN_RESET);
    // HAL_GPIO_WritePin(PA5_PORT, PA5_PIN, HAL_GPIO_PIN_RESET);
    // HAL_GPIO_WritePin(PA6_PORT, PA6_PIN, HAL_GPIO_PIN_SET);
    // HAL_GPIO_WritePin(PA7_PORT, PA7_PIN, HAL_GPIO_PIN_RESET);
    // HAL_GPIO_WritePin(PA8_PORT, PA8_PIN, HAL_GPIO_PIN_SET);
    bsp_board_led_set(false);
    bsp_green_led_set(false);
    bsp_buzzer_set(true);
    bsp_red_led_set(true);
}

bool app_init(void)
{
    if (!bsp_exti_init(emergency_stop_callback))
    {
    return false;
    }

    bsp_relay_set(true);
    bsp_board_led_set(true);
    bsp_green_led_set(true);
    bsp_buzzer_set(false);
    bsp_red_led_set(false);

    const char msg[] = "[INIT] System initialized\r\n";
    bsp_uart_send(msg, sizeof(msg) - 1, 100);
    return true;
}

void app_run(void)
{
    uint8_t rx_data;

    const char emerg_msg[] = "[FAULT] Emergency stop detected\r\n";
      const char relayoff_msg[] = "[SAFE] Relay OFF\r\n";
      if (emergency_flag == 1 && !log_sent)
      {
        bsp_uart_send(emerg_msg, sizeof(emerg_msg) - 1, 100);
        bsp_uart_send(relayoff_msg, sizeof(relayoff_msg), 100);
        log_sent = true;
      }

      if (bsp_uart_receive(&rx_data, sizeof(rx_data), 10))
      {
        bsp_uart_send(&rx_data, sizeof(rx_data), 10);
      }
}