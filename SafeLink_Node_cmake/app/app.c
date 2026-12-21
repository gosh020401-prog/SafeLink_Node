#include "app.h"
#include "bsp_gpio.h"
#include "bsp_uart.h"
#include "bsp_exti.h"
#include "stm32c5xx_hal_flash.h"
#include <stdbool.h>
#include <stdint.h>

#define UART_RX_BUFFER_SIZE 64

static volatile uint8_t emergency_flag = 0;
static bool log_sent = false;

static void emergency_stop_callback(void)
{
    bsp_relay_set(false);
    emergency_flag = 1;

    bsp_board_led_set(false);
    bsp_green_led_set(false);
    bsp_buzzer_set(true);
    bsp_red_led_set(true);
}

bool app_init(void)
{
    bsp_relay_set(false);
    bsp_board_led_set(true);
    bsp_green_led_set(true);
    bsp_red_led_set(false);
    bsp_buzzer_set(false);
    
    if(!bsp_exti_init(emergency_stop_callback))
    {
      return false;
    }
    
    if(bsp_exti_is_emergency_active() || emergency_flag)
    {
      emergency_stop_callback();
    }

    const char msg[] = "[INIT] System initialized\r\n";
    bsp_uart_send(msg, sizeof(msg) - 1, 100);
    
    return bsp_uart_dma_start();
  }
  
  void app_run(void)
  {
    uint8_t rx_buffer[UART_RX_BUFFER_SIZE];
    uint32_t rx_size;

    const char emerg_msg[] = "[FAULT] Emergency stop detected\r\n";
    const char relayoff_msg[] = "[SAFE] Relay OFF\r\n";

    if(emergency_flag == 1 && !log_sent)
    {
      bsp_uart_send(emerg_msg, sizeof(emerg_msg) - 1, 100);
      bsp_uart_send(relayoff_msg, sizeof(relayoff_msg), 100);
      log_sent = true;
    }

    if(bsp_uart_get_rx_data(rx_buffer, &rx_size))
    {
      bsp_uart_send(&rx_buffer, rx_size, 100);
      bsp_uart_dma_start();
    }
}