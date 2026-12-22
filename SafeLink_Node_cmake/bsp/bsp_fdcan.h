#pragma once

#include <stdbool.h>
#include <stdint.h>

#define FDCAN_MAX_DATA_SIZE 64U

typedef struct
{
    uint32_t id;
    uint8_t len;
    uint8_t data[FDCAN_MAX_DATA_SIZE];
} fdcan_frame_t;

bool bsp_fdcan_init(void);
bool bsp_fdcan_send(const fdcan_frame_t *frame);
bool bsp_fdcan_receive(fdcan_frame_t *frame);