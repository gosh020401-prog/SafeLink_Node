#include "bsp_exti.h"
#include "mx_gpio_default.h"
#include <sys/_types.h>

static void (*emergency_callback)(void) = NULL;

static void exti_callback(hal_exti_handle_t *hexti, hal_exti_trigger_t trigger)
{
    (void)hexti;
    (void)trigger;

    if (emergency_callback != NULL)
    {
        emergency_callback();
    }
}

bool bsp_exti_init(void (*callback)(void))
{
    if (callback == NULL)
    {
        return false;
    }

    emergency_callback = callback;

    hal_exti_handle_t *hexti13 = mx_gpio_default_exti13_gethandle();
    hal_exti_handle_t *hexti0 = mx_gpio_default_exti0_gethandle();

    HAL_EXTI_Disable(hexti13);
    HAL_EXTI_Disable(hexti0);

    if (HAL_EXTI_RegisterTriggerCallback(hexti13, exti_callback) != HAL_OK)
    {
        return false;
    }

    if (HAL_EXTI_RegisterTriggerCallback(hexti0, exti_callback) != HAL_OK)
    {
        return false;
    }

    if (HAL_EXTI_Enable(hexti13, HAL_EXTI_MODE_INTERRUPT) != HAL_OK)
    {
        return false;
    }

    return HAL_EXTI_Enable(hexti0, HAL_EXTI_MODE_INTERRUPT) == HAL_OK;
}

bool bsp_exti_is_emergency_active(void)
{
    return HAL_GPIO_ReadPin(PC13_PORT, PC13_PIN) == HAL_GPIO_PIN_SET ||
           HAL_GPIO_ReadPin(PC0_PORT, PC0_PIN) == HAL_GPIO_PIN_SET;
}