#include "bsp_iwdg.h"
#include "stm32c5xx_hal_iwdg.h"

#define IWDG_TIMEOUT_MS 1000U

static hal_iwdg_handle_t iwdg_handle;

bool bsp_iwdg_start(void)
{
    if (HAL_IWDG_Init(&iwdg_handle, HAL_IWDG1) != HAL_OK)
    {
        return false;
    }

    return HAL_IWDG_Start(&iwdg_handle, 0U, IWDG_TIMEOUT_MS, 0U) == HAL_OK;
}

void bsp_iwdg_refresh(void)
{
    (void)HAL_IWDG_Refresh(&iwdg_handle);
}
