#include "bsp_uart.h"
#include "mx_gpio_default.h"
#include "mx_usart2.h"
#include "stm32c5xx_hal_uart.h"
#include <string.h>

#define UART_RX_BUFFER_SIZE 64

static volatile bool rx_ready = false;
static uint8_t rx_buffer[UART_RX_BUFFER_SIZE];
static volatile uint32_t rx_size = 0;

bool bsp_uart_get_rx_data(uint8_t *data, uint32_t *size)
{
    if(!rx_ready)
    {
        return false;
    }

    memcpy(data, rx_buffer, rx_size);
    *size = rx_size;

    rx_ready = false;

    return true;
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
        rx_size = size_byte;
        rx_ready = true;
    }
}