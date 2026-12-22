#include "app.h"
#include "bsp_gpio.h"
#include "bsp_uart.h"
#include "bsp_exti.h"
#include "packet.h"
#include "arbitration.h"
#include "stm32c5xx_hal_flash.h"
#include "bsp_fdcan.h"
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
    
    if(!bsp_uart_init())
    {
      return false;
    }

    if(!bsp_fdcan_init())
    {
      return false;
    }

    fdcan_frame_t tx_frame = {
    .id = 0x123,
    .len = 10,
    .data = {
        0xAA, 0x04, 0x10, 0x65,
        0x11, 0x22, 0x33, 0x44,
        0x34, 0xCD
      }
    };

    if(!bsp_fdcan_send(&tx_frame))
    {
      return false;
    }

    const char tx_msg[] = "[FDCAN TX] ID=0x123 LEN=10 DATA=AA 04 10 65 11 22 33 44 34 CD\r\n";

    bsp_uart_send(tx_msg, sizeof(tx_msg) - 1, 100);

    return true;
  }
  
void app_run(void)
{
    uint8_t data;
    packet_t received_packet;
    char log[64];

    const char emerg_msg[] = "[FAULT] Emergency stop detected\r\n";
    const char relayoff_msg[] = "[SAFE] Relay OFF\r\n";

    if(emergency_flag == 1 && !log_sent)
    {
        bsp_uart_send(emerg_msg, sizeof(emerg_msg) - 1, 100);
        bsp_uart_send(relayoff_msg, sizeof(relayoff_msg) - 1, 100);
        log_sent = true;
    }

    if(bsp_uart_read_byte(&data))
    {
        if(data == 0xF1)
        {
            fdcan_frame_t test_frame = {
                .id = 0x123,
                .len = 10,
                .data = {
                    0xAA, 0x04, 0x10, 0x66,
                    0x11, 0x22, 0x33, 0x44,
                    0xE6, 0x23
                }
              };
            bsp_fdcan_send(&test_frame);

            return;
          }

        if(data == 0xF2)
        {
            packet_seq_reset(HOST_RASPBERRY_PI);
            const char msg[] = "[SEQ] Raspberry Pi Reset";
            bsp_uart_send(msg, sizeof(msg) - 1, 100);

            return;
        }

        if(packet_parser_feed(data))
        {
            packet_get_data(&received_packet);
            arbitration_submit(HOST_RASPBERRY_PI, &received_packet);
        }
    }

    fdcan_frame_t rx_frame;
    if (bsp_fdcan_receive(&rx_frame))
    {
        packet_t fdcan_packet;

        if (packet_decode_frame(rx_frame.data, rx_frame.len, &fdcan_packet))
        {
            arbitration_submit(HOST_JETSON, &fdcan_packet);
        }
        else
        {
            const char msg[] = "[FDCAN ERROR] Failed Decoding\r\n";
            bsp_uart_send(msg, sizeof(msg) - 1, 100);
        }
    }

    host_id_t selected_host;
    packet_t selected_packet;

    if(arbitration_select(&selected_host, &selected_packet))
    {
      const char *host_name;

      if (selected_host == HOST_JETSON)
      {
          host_name = "Jetson";
      }
      else
      {
          host_name = "Raspberry Pi";
      }
      snprintf(log, sizeof(log), "[ARBITRATION] HOST=%s CMD=0x%02X SEQ=%u\r\n", host_name, (unsigned int)selected_packet.cmd, (unsigned int)selected_packet.seq);
      bsp_uart_send(log, strlen(log), 100);

      for (uint8_t i = 0; i < selected_packet.len; i++)
      {
          snprintf(log, sizeof(log), "%02X ",
                  (unsigned int)selected_packet.payload[i]);

          bsp_uart_send(log, strlen(log), 100);
      }
      bsp_uart_send("\r\n", 2, 100);
    }
}