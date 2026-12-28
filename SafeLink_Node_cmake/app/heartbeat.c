#include "heartbeat.h"
#include "packet.h"
#include "stm32c5xx_hal.h"
#include <stdbool.h>
#include <stdint.h>

#define HEARTBEAT_TIMEOUT_MS 200U

typedef struct
{
    uint32_t last_rx_tick;
    bool alive;
} heartbeat_state_t;

static heartbeat_state_t jetson_state;
static heartbeat_state_t raspberry_pi_state;
static bool pi_timeout_pending;
static uint32_t pi_timeout_last_rx_tick;
static uint32_t pi_timeout_tick;

void heartbeat_init(void)
{
    jetson_state.alive = false;
    jetson_state.last_rx_tick = 0;

    raspberry_pi_state.alive = false;
    raspberry_pi_state.last_rx_tick = 0;

    pi_timeout_pending = false;
}

void heartbeat_receive(host_id_t host, uint32_t now)
{
    if(host == HOST_STM)
    {
        jetson_state.alive = true;
        jetson_state.last_rx_tick = now;
    }
    else if(host == HOST_RASPBERRY_PI)
    {
        raspberry_pi_state.alive = true;
        raspberry_pi_state.last_rx_tick = now;
        pi_timeout_pending = false;
    }
}

bool heartbeat_is_alive(host_id_t host)
{
    if(host == HOST_STM)
    {
        return jetson_state.alive;
    }
    else if(host == HOST_RASPBERRY_PI)
    {
        return raspberry_pi_state.alive;
    }
    return false;
}

void heartbeat_update(uint32_t now)
{
    if(jetson_state.alive)
    {
        uint32_t elapsed = now - jetson_state.last_rx_tick;
        if(elapsed >= HEARTBEAT_TIMEOUT_MS)
        {
            jetson_state.alive = false;
            packet_seq_reset(HOST_STM);
        }
    }
    
    if(raspberry_pi_state.alive)
    {
        uint32_t elapsed = now - raspberry_pi_state.last_rx_tick;
        if (elapsed >= HEARTBEAT_TIMEOUT_MS)
        {
            pi_timeout_last_rx_tick = raspberry_pi_state.last_rx_tick;
            pi_timeout_tick = now;
            pi_timeout_pending = true;

            raspberry_pi_state.alive = false;
            packet_seq_reset(HOST_RASPBERRY_PI);
        }
    }
}

bool heartbeat_take_pi_timeout(uint32_t *t_rx, uint32_t *t_timeout)
{
    if (!pi_timeout_pending)
    {
        return false;
    }

    *t_rx = pi_timeout_last_rx_tick;
    *t_timeout = pi_timeout_tick;
    pi_timeout_pending = false;

    return true;
}