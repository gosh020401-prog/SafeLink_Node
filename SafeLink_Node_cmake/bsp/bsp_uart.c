#include "bsp_uart.h"
#include "mx_usart2.h"

bool bsp_uart_send(const void *data, uint32_t size, uint32_t timeout)
{
    return HAL_UART_Transmit(mx_usart2_uart_gethandle(), data, size, timeout) == HAL_OK;
}

bool bsp_uart_receive(void *data, uint32_t size, uint32_t timeout)
{
    return HAL_UART_Receive(mx_usart2_uart_gethandle(), data, size, timeout) == HAL_OK;
}