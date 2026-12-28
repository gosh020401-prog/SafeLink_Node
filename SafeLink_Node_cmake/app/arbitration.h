#pragma once

#include "packet.h"

bool arbitration_submit(host_id_t host, const packet_t *packet);
bool arbitration_select(host_id_t *source, packet_t *out, bool jetson_alive, bool pi_alive);