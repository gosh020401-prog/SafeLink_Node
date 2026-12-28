#include "fsm.h"

static fsm_state_t current_state;

void fsm_init(void)
{
    current_state = STATE_IDLE;
}

void fsm_update(bool jetson_alive, bool pi_alive, bool emergency)
{
    switch (current_state)
    {
        case STATE_IDLE:
            if (emergency)
            {
                current_state = STATE_SAFE;
            }
            else if (jetson_alive || pi_alive)
            {
                current_state = STATE_RUN;
            }
            break;

        case STATE_RUN:
            if (emergency || (!jetson_alive && !pi_alive))
            {
                current_state = STATE_SAFE;
            }
            break;

        case STATE_SAFE:
            break;

        default:
            current_state = STATE_SAFE;
            break;
    }
}

fsm_state_t fsm_get_state(void)
{
    return current_state;
}