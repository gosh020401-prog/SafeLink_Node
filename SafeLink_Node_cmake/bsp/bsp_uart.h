#pragma once

#include <stdbool.h>
#include <stdint.h>

bool bsp_uart_send(const void *data, uint32_t size, uint32_t timeout);
bool bsp_uart_receive(void *data, uint32_t size, uint32_t timeout);