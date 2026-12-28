#include "can_host.h"
#include "heartbeat_frame.h"
#include "bsp_fdcan.h"
#include "bsp_gpio.h"
#include "mx_usart2.h"
#include "stm32c5xx_hal.h"
#include <stdio.h>
#include <string.h>

#define HOST_CAN_ID 0x123U
#define PERIOD_MS 50U
#define FRAME_COUNT 40U
#define QUIET_MS 300U

static void log_text(const char *text)
{
    (void)HAL_UART_Transmit(mx_usart2_uart_gethandle(), text, strlen(text), 30U);
}

void can_host_run(void)
{
    fdcan_frame_t frame = {.id = HOST_CAN_ID, .len = HEARTBEAT_SIZE};
    uint8_t sequence = 0U;
    uint32_t sent = 0U;
    uint32_t last_tx = 0U;
    bool running = false;
    uint8_t trial = 'H';
    bool cooling_down = false;

    bsp_relay_set(false);
    if (!bsp_fdcan_init())
    {
        log_text("[ERROR] CAN init failed\r\n");
        return;
    }
    log_text("[READY] CAN_Host FD 500k BRS=0 ID=123 H=heartbeat R=relay-on F=relay-off S=stop\r\n");
    for (;;)
    {
        uint8_t key;
        if (cooling_down && HAL_GetTick() - last_tx >= QUIET_MS)
        {
            cooling_down = false;
            log_text("[READY] H=heartbeat R=relay-on F=relay-off S=stop\r\n");
        }
        if (HAL_UART_Receive(mx_usart2_uart_gethandle(), &key, 1U, 1U) == HAL_OK)
        {
            if ((key == 'H' || key == 'R' || key == 'F') && !running && !cooling_down)
            {
                trial = key;
                sent = 0U;
                running = true;
                log_text(trial == 'R' ? "[START] relay-on once period=50ms count=40\r\n"
                         : trial == 'F' ? "[START] relay-off once period=50ms count=40\r\n"
                                     : "[START] heartbeat only period=50ms count=40\r\n");
                bsp_board_led_set(true);
            }
            else if (key == 'S' && running)
            {
                running = false;
                cooling_down = true;
                bsp_board_led_set(false);
                log_text("[STOP] manual\r\n");
            }
        }
        uint32_t now = HAL_GetTick();
        if (!running || (sent > 0U && now - last_tx < PERIOD_MS))
        {
            continue;
        }
        last_tx = now;
        if (trial != 'H' && sent == 2U)
        {
            frame.len = RELAY_SIZE;
            relay_encode(frame.data, sequence, trial == 'R');
        }
        else
        {
            frame.len = HEARTBEAT_SIZE;
            heartbeat_encode(frame.data, sequence);
        }
        bool ok = bsp_fdcan_send(&frame);
        char msg[96];
        if (!ok)
        {
            running = false;
            cooling_down = true;
            bsp_board_led_set(false);
            snprintf(msg, sizeof(msg), "[ERROR] TX SEQ=%u PSR=%08lX ECR=%08lX\r\n",
                     (unsigned)sequence, (unsigned long)FDCAN1->PSR, (unsigned long)FDCAN1->ECR);
            log_text(msg);
            continue;
        }
        snprintf(msg, sizeof(msg), "[TX] t=%lu SEQ=%u CRC=%02X%02X CMD=0x%02X\r\n",
                 (unsigned long)now, (unsigned)sequence, (unsigned)frame.data[frame.len - 1U],
                 (unsigned)frame.data[frame.len - 2U], (unsigned)frame.data[2]);
        log_text(msg);
        sequence++;
        sent++;
        if (sent == FRAME_COUNT)
        {
            running = false;
            cooling_down = true;
            bsp_board_led_set(false);
            log_text("[DONE] TX=40\r\n");
        }
    }
}
