#pragma once

#include <stdbool.h>

void bsp_relay_set(bool enabled);
void bsp_board_led_set(bool enabled);
void bsp_red_led_set(bool enabled);
void bsp_green_led_set(bool enabled);
void bsp_buzzer_set(bool enabled);

