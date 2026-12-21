#pragma once

#include <stdint.h>

#define CRC16_POLYNOMIAL 0x1021U
#define CRC16_INIT_VALUE 0xFFFFU

uint16_t crc16_calculate(const uint8_t *data, uint32_t len);