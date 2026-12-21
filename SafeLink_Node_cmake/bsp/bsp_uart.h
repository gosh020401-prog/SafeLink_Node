#pragma once

#include <stdbool.h>
#include <stdint.h>

bool bsp_uart_send(const void *data, uint32_t size, uint32_t timeout);
bool bsp_uart_dma_start(void);
bool bsp_uart_read_byte(uint8_t *data);
bool bsp_uart_init(void);