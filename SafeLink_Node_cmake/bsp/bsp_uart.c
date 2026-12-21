#include "bsp_uart.h"
#include "mx_gpio_default.h"
#include "mx_usart2.h"
#include "stm32c5xx_hal_uart.h"
#include <stdint.h>
#include "ring_buffer.h"

#define UART_RX_BUFFER_SIZE 64

static uint8_t rx_buffer[UART_RX_BUFFER_SIZE];
static volatile uint32_t rx_overflow_count = 0;
static ring_buffer_t rx_ring;

bool bsp_uart_init(void)
{
    ring_buffer_init(&rx_ring);
    return bsp_uart_dma_start();
}

bool bsp_uart_read_byte(uint8_t *data)
{
    return ring_buffer_pop(&rx_ring, data);
}

bool bsp_uart_send(const void *data, uint32_t size, uint32_t timeout)
{
    return HAL_UART_Transmit(mx_usart2_uart_gethandle(), data, size, timeout) == HAL_OK;
}

bool bsp_uart_dma_start(void)
{
    return HAL_UART_ReceiveToIdle_DMA(mx_usart2_uart_gethandle(), rx_buffer, sizeof(rx_buffer)) == HAL_OK;
}

void HAL_UART_RxCpltCallback(hal_uart_handle_t *huart, uint32_t size_byte, hal_uart_rx_event_types_t rx_event)
{
    if(huart == mx_usart2_uart_gethandle())
    {
        for(int i = 0; i < size_byte; i++)
        {
            if(!ring_buffer_push(&rx_ring, rx_buffer[i]))
            {
                rx_overflow_count++;
            }
        }
        bsp_uart_dma_start();
    }
}