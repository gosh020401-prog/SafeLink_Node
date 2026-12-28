#pragma once

#include <stdint.h>
#include <stdbool.h>
#include "arbitration.h"

void heartbeat_init(void);
void heartbeat_receive(host_id_t host, uint32_t now);
void heartbeat_update(uint32_t now);
bool heartbeat_is_alive(host_id_t host);
bool heartbeat_take_pi_timeout(uint32_t *t_rx, uint32_t *t_timeout);