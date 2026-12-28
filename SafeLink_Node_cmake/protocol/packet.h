#pragma once

#include <stdint.h>
#include <stdbool.h>

#define HEARTBEAT_CMD 0x01
#define RELAY_CMD 0x10U
#define PACKET_SOF 0xAA
#define PACKET_MAX_PAYLOAD_SIZE 32

typedef enum
{
    WAIT_SOF,
    READ_LEN,
    READ_CMD,
    READ_SEQ,
    READ_PAYLOAD,
    READ_CRC_LOW,
    READ_CRC_HIGH
} parser_state_t;

typedef struct
{
    uint8_t len;                                    // PAY_LOAD 길이
    uint8_t cmd;                                    // 명령 번호
    uint8_t seq;                                    // 시퀀스 번호
    uint8_t payload[PACKET_MAX_PAYLOAD_SIZE];       // 실제 데이터
    uint16_t crc;                                   // 수신된 16비트 CRC
} packet_t;

typedef enum
{
    HOST_STM,
    HOST_RASPBERRY_PI,
    HOST_COUNT
} host_id_t;

void packet_parse_init(void);
bool packet_parser_feed(uint8_t data);
void packet_get_data(packet_t *out);
bool packet_decode_frame(const uint8_t *data, uint8_t data_len, packet_t *out);
bool packet_seq_reset(host_id_t host);