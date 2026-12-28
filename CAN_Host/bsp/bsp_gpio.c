#include "bsp_gpio.h"
#include "mx_gpio_default.h"
#include "stm32c5xx_hal_gpio.h"

void bsp_relay_set(bool enabled)
{
    HAL_GPIO_WritePin(PA10_PORT, PA10_PIN, enabled ? PA10_ACTIVE_STATE : PA10_INACTIVE_STATE);
}

void bsp_board_led_set(bool enabled)
{
    HAL_GPIO_WritePin(PA5_PORT, PA5_PIN, enabled ? PA5_ACTIVE_STATE : PA5_INACTIVE_STATE);
}

void bsp_buzzer_set(bool enabled)
{
    HAL_GPIO_WritePin(PA8_PORT, PA8_PIN, enabled ? PA8_ACTIVE_STATE : PA8_INACTIVE_STATE);
}

void bsp_red_led_set(bool enabled)
{
    HAL_GPIO_WritePin(PA6_PORT, PA6_PIN, enabled ? PA6_ACTIVE_STATE : PA6_INACTIVE_STATE);
}

void bsp_green_led_set(bool enabled)
{
    HAL_GPIO_WritePin(PA7_PORT, PA7_PIN, enabled ? PA7_ACTIVE_STATE : PA7_INACTIVE_STATE);
}