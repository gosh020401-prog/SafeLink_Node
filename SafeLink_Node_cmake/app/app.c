#include "app.h"
#include "fsm.h"
#include "bsp_gpio.h"
#include "bsp_uart.h"
#include "bsp_exti.h"
#include "heartbeat.h"
#include "packet.h"
#include "arbitration.h"
#include "stm32c5xx_hal.h"
#include "stm32c5xx_hal_flash.h"
#include "stm32c5xx_hal_rcc.h"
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
}

bool app_init(uint32_t reset_flags)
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
    heartbeat_init();
    fsm_init();

    if(!bsp_uart_init())
    {
      return false;
    }

    char reset_msg[48];
    int reset_len = snprintf(reset_msg, sizeof(reset_msg), "[BOOT] Reset flags=0x%08lX IWDG=%u\r\n", (unsigned long)reset_flags, (unsigned)((reset_flags & HAL_RCC_RESET_FLAG_IWDG) != 0U));
    if (reset_len > 0 && (size_t)reset_len < sizeof(reset_msg))
    {
        bsp_uart_send(reset_msg, (uint32_t)reset_len, 100);
    }

    if(!bsp_fdcan_init())
    {
      return false;
    }

    const char msg[] = "[INIT] System initialized\r\n";
    bsp_uart_send(msg, sizeof(msg) - 1, 100);
    return true;
}
  
static void update_control_owner(bool jetson_alive,
                                 bool pi_alive)
{
    static host_id_t previous_owner = HOST_COUNT;

    host_id_t current_owner = HOST_COUNT;

    if(jetson_alive)
    {
        current_owner = HOST_STM;
    }
    else if(pi_alive)
    {
        current_owner = HOST_RASPBERRY_PI;
    }

    if(previous_owner != current_owner)
    {
        bsp_relay_set(false);
        previous_owner = current_owner;
    }
}

void app_run(void)
{
    uint8_t data;
    packet_t received_packet;
    fsm_state_t state;
    static bool jetson_prev_alive = false;
    static bool pi_prev_alive = false;
    heartbeat_update(HAL_GetTick());
    bool jetson_alive = heartbeat_is_alive(HOST_STM);
    bool pi_alive = heartbeat_is_alive(HOST_RASPBERRY_PI);
    update_control_owner(jetson_alive, pi_alive);

    char log[64];

    fsm_update(jetson_alive, pi_alive, emergency_flag);
    state = fsm_get_state();
    if(state == STATE_SAFE)
    {
      bsp_relay_set(false);
      uint32_t t_off = HAL_GetTick();
      uint32_t t_rx;
      uint32_t t_timeout;

      if (emergency_flag == 0U &&
          !jetson_alive &&
          !pi_alive &&
          heartbeat_take_pi_timeout(&t_rx, &t_timeout))
      {
          char timing_log[96];
          int len = snprintf(timing_log, sizeof(timing_log),
                            "[TIMING] detect=%lu ms off_after_detect=%lu ms total=%lu ms\r\n", (unsigned long)(t_timeout - t_rx), (unsigned long)(t_off - t_timeout), (unsigned long)(t_off - t_rx));

          if (len > 0 && (size_t)len < sizeof(timing_log))
          {
              bsp_uart_send(timing_log, (uint32_t)len, 100);
          }
      }
      bsp_green_led_set(false);
      bsp_board_led_set(false);
      bsp_red_led_set(true);
      bsp_buzzer_set(true);
    }
    else if(state == STATE_IDLE)
    {
      bsp_relay_set(false);
      bsp_green_led_set(false);
      bsp_board_led_set(false);
      bsp_red_led_set(false);
      bsp_buzzer_set(false);
    }
    else if(state == STATE_RUN)
    {
      bsp_green_led_set(true);
      bsp_board_led_set(true);
      bsp_red_led_set(false);
      bsp_buzzer_set(false);
    }

    if(jetson_prev_alive != jetson_alive)
    {
      if(jetson_alive)
      {
        const char jetson_alive_msg[] = "[HEARTBEAT] Jetson ONLINE\r\n";
        bsp_uart_send(jetson_alive_msg, sizeof(jetson_alive_msg) - 1, 100);
      }
      else
      {
        const char jetson_timeout_msg[] = "[HEARTBEAT] Jetson TIMEOUT!\r\n";
        bsp_uart_send(jetson_timeout_msg, sizeof(jetson_timeout_msg) - 1, 100);
      }
      jetson_prev_alive = jetson_alive;
    }
    if(pi_prev_alive != pi_alive)
    {
      if(pi_alive)
      {
        const char pi_alive_msg[] = "[HEARTBEAT] Raspberry Pi ONLINE\r\n";
        bsp_uart_send(pi_alive_msg, sizeof(pi_alive_msg) - 1, 100);
      }
      else
      {
        const char pi_timeout_msg[] = "[HEARTBEAT] Raspberry Pi TIMEOUT!\r\n";
        bsp_uart_send(pi_timeout_msg, sizeof(pi_timeout_msg) - 1, 100);
      }
      pi_prev_alive = pi_alive;
    }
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
        if(packet_parser_feed(data))
        {
          packet_get_data(&received_packet);
          if(received_packet.cmd == HEARTBEAT_CMD)
          {
            heartbeat_receive(HOST_RASPBERRY_PI, HAL_GetTick());
          }
          else if (!heartbeat_is_alive(HOST_STM) && heartbeat_is_alive(HOST_RASPBERRY_PI) && received_packet.cmd == RELAY_CMD && received_packet.len == 1 && received_packet.payload[0] <= 1)
          {
            arbitration_submit(HOST_RASPBERRY_PI, &received_packet);
          }
        }
    }

    fdcan_frame_t rx_frame;
    if (bsp_fdcan_receive(&rx_frame))
    {
        packet_t fdcan_packet;

        if (packet_decode_frame(rx_frame.data, rx_frame.len, &fdcan_packet))
        {
          if(fdcan_packet.cmd == HEARTBEAT_CMD)
          {
            heartbeat_receive(HOST_STM, HAL_GetTick());
          }
          else if (heartbeat_is_alive(HOST_STM) &&
                   fdcan_packet.cmd == RELAY_CMD && fdcan_packet.len == 1U &&
                   fdcan_packet.payload[0] <= 1U)
          {
            arbitration_submit(HOST_STM, &fdcan_packet);
          }
        }
        else
        {
            const char msg[] = "[FDCAN ERROR] Failed Decoding\r\n";
            bsp_uart_send(msg, sizeof(msg) - 1, 100);
        }
    }

    host_id_t selected_host;
    packet_t selected_packet;

    heartbeat_update(HAL_GetTick());

    jetson_alive = heartbeat_is_alive(HOST_STM);
    pi_alive = heartbeat_is_alive(HOST_RASPBERRY_PI);

    update_control_owner(jetson_alive, pi_alive);

    if (arbitration_select(&selected_host, &selected_packet, jetson_alive, pi_alive))
    {
        /* Refresh expiry before applying a command after receive processing. */
        heartbeat_update(HAL_GetTick());
        fsm_update(heartbeat_is_alive(HOST_STM),
                   heartbeat_is_alive(HOST_RASPBERRY_PI), emergency_flag != 0U);

        /* The EXTI callback must not run between the final check and GPIO write. */
        uint32_t previous_primask = __get_PRIMASK();
        __disable_irq();
        if (fsm_get_state() == STATE_RUN && emergency_flag == 0U &&
            !bsp_exti_is_emergency_active() && heartbeat_is_alive(selected_host))
        {
            bsp_relay_set(selected_packet.payload[0] == 1U);
        }
        __set_PRIMASK(previous_primask);

        if (fsm_get_state() == STATE_SAFE || emergency_flag != 0U)
        {
            bsp_relay_set(false);
            return;
        }
      const char *host_name;

      if (selected_host == HOST_STM)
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