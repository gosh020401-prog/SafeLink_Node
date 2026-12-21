#include "packet.h"
#include "crc16.h"
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
static parser_state_t state = WAIT_SOF;
static packet_t packet;
static uint8_t payload_index = 0;
static uint32_t crc_error_count = 0;
static uint8_t last_seq = 0;
static bool seq_initialized = false;
static uint32_t seq_error_count = 0;

void packet_parse_init(void)
{
    state = WAIT_SOF;
    payload_index = 0;
}

void packet_get_data(packet_t *out)
{
    *out = packet;
}

static bool packet_seq_validate(uint8_t seq)
{
    // 최초 수신 여부 확인
    if(!seq_initialized)
    {
        last_seq = seq;
        seq_initialized = true;
        return seq_initialized;
    }

    uint8_t expected_seq = (uint8_t)(last_seq + 1);

    if(seq != expected_seq)
    {
        seq_error_count++;
        return false;
    }

    last_seq = seq;
    return true;
}

static bool packet_crc_validate(const packet_t *pkt)
{
    uint8_t crc_data[3 + PACKET_MAX_PAYLOAD_SIZE];

    crc_data[0] = pkt->len;
    crc_data[1] = pkt->cmd;
    crc_data[2] = pkt->seq;

    memcpy(&crc_data[3], pkt->payload, pkt->len);

    uint16_t calculated_crc = crc16_calculate(crc_data, 3 + pkt->len);

    return calculated_crc == pkt->crc;
}

bool packet_parser_feed(uint8_t data)
{
    switch (state)
    {
        case WAIT_SOF:
            if(data == PACKET_SOF)
            {
                state = READ_LEN;
            }
            break;

        case READ_LEN:
            if(data > PACKET_MAX_PAYLOAD_SIZE)
            {
                packet_parse_init();
            }
            else
            {
                packet.len = data;
                state = READ_CMD;
            }
            break;

        case READ_CMD:
            packet.cmd = data;
            state = READ_SEQ;
            break;

        case READ_SEQ:
            packet.seq = data;

            if(packet.len == 0)
            {
                state = READ_CRC_LOW;
            }
            else
            {
                state = READ_PAYLOAD;
            }
            break;

        case READ_PAYLOAD:
            packet.payload[payload_index] = data;
            payload_index++;

            if(payload_index >= packet.len)
                state = READ_CRC_LOW;
            break;

        case READ_CRC_LOW:
            packet.crc = data;
            state = READ_CRC_HIGH;
            break;

        case READ_CRC_HIGH:
            packet.crc |= (uint16_t)data << 8;

            if (!packet_crc_validate(&packet))
            {
                crc_error_count++;
                packet_parse_init();
                return false;
            }

            if (!packet_seq_validate(packet.seq))
            {
                packet_parse_init();
                return false;
            }

            packet_parse_init();
            return true;

        default:
            break;
    }

    return false;
}
