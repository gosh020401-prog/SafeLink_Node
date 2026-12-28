#pragma once
#include <stdint.h>

#define HEARTBEAT_SIZE 6U
#define RELAY_SIZE 7U
void heartbeat_encode(uint8_t out[HEARTBEAT_SIZE], uint8_t sequence);
void relay_encode(uint8_t out[RELAY_SIZE], uint8_t sequence, uint8_t on);
