#pragma once

#include <stdbool.h>

typedef enum
{
    STATE_IDLE,
    STATE_RUN,
    STATE_SAFE
} fsm_state_t;

void fsm_init(void);
void fsm_update(bool jetson_alive, bool pi_alive, bool emergency);
fsm_state_t fsm_get_state(void);