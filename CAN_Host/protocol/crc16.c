#include "crc16.h"

uint16_t crc16_calculate(const uint8_t *data, uint32_t len)
{
    uint16_t crc = CRC16_INIT_VALUE;

    for (uint32_t i = 0; i < len; i++)
    {
        crc ^= (uint16_t)data[i] << 8;

        for (uint32_t bit = 0; bit < 8; bit++)
        {
            if (crc & 0x8000)
            {
                crc = (crc << 1) ^ CRC16_POLYNOMIAL;
            }
            else
            {
                crc = crc << 1;
            }
        }
    }

    return crc;
}
