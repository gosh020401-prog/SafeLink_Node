#include "arbitration.h"
#include "mx_gpio_default.h"
#include "packet.h"
#include <stdbool.h>
#include <stddef.h>

typedef struct
{
    bool valid;
    packet_t packet;
} pending_command_t;

static pending_command_t pending_commands[HOST_COUNT] = {0};

bool arbitration_submit(host_id_t host, const packet_t *packet)
{
    if((unsigned int)host >= HOST_COUNT)
    {
        return false;
    }

    if(packet == NULL)
    {
        return false;
    }

    pending_commands[host].packet = *packet;

    pending_commands[host].valid = true;
    return true;
}

bool arbitration_select(host_id_t *source, packet_t *out, bool jetson_alive, bool pi_alive)
{
    if(source == NULL || out == NULL)
    {
        return false;
    }

    bool selected = false;

    if(jetson_alive)
    {
        if(pending_commands[HOST_STM].valid)
        {
            *source = HOST_STM;
            *out = pending_commands[HOST_STM].packet;
            selected  = true;
        }
    }
    else if(pi_alive)
    {
        if(pending_commands[HOST_RASPBERRY_PI].valid)
        {
           *source = HOST_RASPBERRY_PI;
            *out = pending_commands[HOST_RASPBERRY_PI].packet;
            selected  = true; 
        }
    }

    pending_commands[HOST_STM].valid = false;
    pending_commands[HOST_RASPBERRY_PI].valid = false;

    return selected;
}