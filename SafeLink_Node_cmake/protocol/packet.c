#include "packet.h"
#include "crc16.h"
#include "heartbeat.h"
#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <sys/_intsup.h>
static parser_state_t state = WAIT_SOF;
static packet_t packet;
static uint8_t payload_index = 0;
static uint32_t crc_error_count = 0;
static uint32_t seq_error_count = 0;

typedef struct
{
    // 마지막으로 수락한 seq
    // 최초 수신 여부
    uint8_t last_seq;
    bool seq_initialized;
} seq_state_t;

static seq_state_t host_seq[HOST_COUNT] = {0};

void packet_parse_init(void)
{
    state = WAIT_SOF;
    payload_index = 0;
}

void packet_get_data(packet_t *out)
{
    *out = packet;
}

static bool packet_seq_validate(host_id_t host, uint8_t seq)
{
    if((unsigned int)host >= HOST_COUNT)
    {
        return false;
    }

    seq_state_t *host_state = &host_seq[host];
    
    if(!(host_state->seq_initialized))
    {
        host_state->last_seq = seq;
        host_state->seq_initialized = true;

        return true;
    }

    uint8_t expected_seq = host_state->last_seq + 1;

    if(seq != expected_seq)
    {
        seq_error_count++;

        return false;
    }

    host_state->last_seq = seq;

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
    switch(state)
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

            if (!packet_seq_validate(HOST_RASPBERRY_PI ,packet.seq))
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

bool packet_decode_frame(const uint8_t *data, uint8_t data_len, packet_t *out)
{
    if(data == NULL || out == NULL)
        return false;

    if(data_len < 6)
        return false;

    if(data[0] != PACKET_SOF)
        return false;

    uint8_t len = data[1];

    if(len > PACKET_MAX_PAYLOAD_SIZE)
        return false;

    uint8_t packet_len = 6 + len;

    if(data_len < packet_len)
        return false;

    packet_t packet = {0};

    packet.len = len;
    packet.cmd = data[2];
    packet.seq = data[3];

    memcpy(packet.payload, &data[4], len);

    uint8_t crc_low = data[4+len];
    uint8_t crc_high = data[5+len];

    packet.crc = (crc_high << 8) | crc_low;

    if(!packet_crc_validate(&packet))
    {
        crc_error_count++;
        return false;
    }

    if(!packet_seq_validate(HOST_STM, packet.seq))
    {
        return false;
    }

    
    *out = packet;

    return true;
}

bool packet_seq_reset(host_id_t host)
{
    if((unsigned int)host >= HOST_COUNT)
    {
        return false;
    }

    seq_state_t *host_state = &host_seq[host];

    host_state->last_seq = 0;
    host_state->seq_initialized = false;

    return true;
}
