#include "app.h"
#include "bsp_gpio.h"
#include "bsp_uart.h"
#include "bsp_exti.h"
#include "packet.h"
#include "stm32c5xx_hal_flash.h"
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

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

    packet_parse_init();

    const char msg[] = "[INIT] System initialized\r\n";
    bsp_uart_send(msg, sizeof(msg) - 1, 100);
    
    return bsp_uart_init();
  }
  
  void app_run(void)
{
    uint8_t data;
    packet_t received_packet;
    char log[64];

    const char emerg_msg[] = "[FAULT] Emergency stop detected\r\n";
    const char relayoff_msg[] = "[SAFE] Relay OFF\r\n";

    if (emergency_flag == 1 && !log_sent)
    {
        bsp_uart_send(emerg_msg, sizeof(emerg_msg) - 1, 100);
        bsp_uart_send(relayoff_msg, sizeof(relayoff_msg) - 1, 100);
        log_sent = true;
    }

    if (bsp_uart_read_byte(&data))
    {
        if (packet_parser_feed(data))
        {
            packet_get_data(&received_packet);

            snprintf(log, sizeof(log),
                     "[PACKET] LEN=%u CMD=0x%02X SEQ=%u\r\n",
                     (unsigned int)received_packet.len,
                     (unsigned int)received_packet.cmd,
                     (unsigned int)received_packet.seq);

            bsp_uart_send(log, strlen(log), 100);

            bsp_uart_send("[PAYLOAD] ", 10, 100);

            for (uint32_t i = 0; i < received_packet.len; i++)
            {
                snprintf(log, sizeof(log), "%02X ",
                         (unsigned int)received_packet.payload[i]);

                bsp_uart_send(log, strlen(log), 100);
            }

            bsp_uart_send("\r\n", 2, 100);

            snprintf(log, sizeof(log),
                     "[CRC] 0x%04X\r\n",
                     (unsigned int)received_packet.crc);

            bsp_uart_send(log, strlen(log), 100);
        }
    }
}