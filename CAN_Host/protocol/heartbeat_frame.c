#include "heartbeat_frame.h"
#include "crc16.h"

void heartbeat_encode(uint8_t out[HEARTBEAT_SIZE], uint8_t sequence)
{
    out[0] = 0xAAU;
    out[1] = 0U;
    out[2] = 0x01U;
    out[3] = sequence;
    uint16_t crc = crc16_calculate(&out[1], 3U);
    out[4] = (uint8_t)crc;
    out[5] = (uint8_t)(crc >> 8);
}

void relay_encode(uint8_t out[RELAY_SIZE], uint8_t sequence, uint8_t on)
{
    out[0] = 0xAAU;
    out[1] = 1U;
    out[2] = 0x10U;
    out[3] = sequence;
    out[4] = on ? 1U : 0U;
    uint16_t crc = crc16_calculate(&out[1], 4U);
    out[5] = (uint8_t)crc;
    out[6] = (uint8_t)(crc >> 8);
}
