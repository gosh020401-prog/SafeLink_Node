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

bool arbitration_select(host_id_t *source, packet_t *out)
{
    if(source == NULL || out == NULL)
    {
        return false;
    }

    host_id_t selected_host;

    if(pending_commands[HOST_JETSON].valid)
    {
        selected_host = HOST_JETSON;
    }
    else if(pending_commands[HOST_RASPBERRY_PI].valid)
    {
        selected_host = HOST_RASPBERRY_PI;
    }
    else
    {
        return false;
    }

    *source = selected_host;
    *out = pending_commands[selected_host].packet;
    pending_commands[HOST_JETSON].valid = false;
    pending_commands[HOST_RASPBERRY_PI].valid = false;

    return true;
}