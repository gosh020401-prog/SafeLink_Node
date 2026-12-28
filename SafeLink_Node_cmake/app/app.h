#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "packet.h"
#include "heartbeat.h"

bool app_init(uint32_t reset_flags);
void app_run(void);