#pragma once

#include <stdbool.h>

bool bsp_exti_init(void (*callback)(void));
bool bsp_exti_is_emergency_active(void);