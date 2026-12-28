#include "bsp_fdcan.h"
#include "mx_fdcan1.h"
#include "stm32c5xx_hal_fdcan.h"
#include "stm32c5xx_hal_gpio.h"
#include "stm32c5xx_hal_rcc.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define CAN_STANDARD_ID_MAX 0x7FFU
#define TX_TIMEOUT_MS 10U

static const uint8_t fdcan_dlc_lengths[16] =
{
    0, 1, 2, 3, 4, 5, 6, 7, 8,
    12, 16, 20, 24, 32, 48, 64
};

static uint8_t fdcan_dlc_to_length(uint8_t dlc)
{
    return fdcan_dlc_lengths[dlc];
}

static uint8_t fdcan_length_to_dlc(uint8_t len)
{
    for(int i = 0; i < 16; i++)
    {
        if(fdcan_dlc_lengths[i] >= len)
        {
            return i;
        }
    }

    return 15;
}

bool bsp_fdcan_init(void)
{
    hal_fdcan_handle_t *fdcan = mx_fdcan1_gethandle();

    if (HAL_FDCAN_SetMode(fdcan, HAL_FDCAN_MODE_NORMAL) != HAL_OK ||
        HAL_FDCAN_SetFrameFormat(fdcan, HAL_FDCAN_FRAME_FORMAT_FD_NO_BRS) != HAL_OK ||
        HAL_FDCAN_DisableAutoRetransmission(fdcan) != HAL_OK)
    {
        return false;
    }

    /* NUCLEO-C562RE uses PE2 as the active-high CAN transceiver standby pin. */
    HAL_RCC_GPIOE_EnableClock();
    const hal_gpio_config_t transceiver_config = {
        .mode = HAL_GPIO_MODE_OUTPUT,
        .speed = HAL_GPIO_SPEED_FREQ_LOW,
        .pull = HAL_GPIO_PULL_NO,
        .output_type = HAL_GPIO_OUTPUT_PUSHPULL,
        .init_state = HAL_GPIO_PIN_RESET,
    };
    if (HAL_GPIO_Init(HAL_GPIOE, HAL_GPIO_PIN_2, &transceiver_config) != HAL_OK)
    {
        return false;
    }

    return HAL_FDCAN_Start(fdcan) == HAL_OK;
}


bool bsp_fdcan_send(const fdcan_frame_t *frame)
{
    if (frame == NULL)
    {
        return false;
    }

    if (frame->id > CAN_STANDARD_ID_MAX || frame->len > FDCAN_MAX_DATA_SIZE)
    {
        return false;
    }

    hal_fdcan_tx_header_t tx_header = {0};

    tx_header.b.identifier = frame->id;
    tx_header.b.identifier_type = HAL_FDCAN_ID_STANDARD;
    tx_header.b.frame_type = HAL_FDCAN_FRAME_DATA;
    tx_header.b.data_length = (hal_fdcan_data_length_code_t)fdcan_length_to_dlc(frame->len);
    tx_header.b.frame_format = HAL_FDCAN_HEADER_FRAME_FORMAT_FD_CAN;
    tx_header.b.bit_rate_switch = HAL_FDCAN_BIT_RATE_SWITCH_OFF;
    tx_header.b.error_state_indicator = HAL_FDCAN_ERROR_STATE_IND_ACTIVE;
    tx_header.b.event_fifo_control = HAL_FDCAN_TX_EVENTS_FIFO_DISCARD;

    uint8_t tx_data[FDCAN_MAX_DATA_SIZE] = {0};

    memcpy(tx_data, frame->data, frame->len);
    
    hal_fdcan_handle_t *fdcan = mx_fdcan1_gethandle();
    if (HAL_FDCAN_ReqTransmitMsgFromFIFOQ(fdcan, &tx_header, tx_data) != HAL_OK)
    {
        return false;
    }

    /* Only one outstanding request. FIFO acceptance alone does not prove TX. */
    uint32_t mask = HAL_FDCAN_GetLatestTxFifoQRequestBuffer(fdcan);
    uint32_t start = HAL_GetTick();
    while (HAL_FDCAN_GetTxBufferMessageStatus(fdcan, mask) == HAL_FDCAN_TX_BUFFER_PENDING)
    {
        if (HAL_GetTick() - start >= TX_TIMEOUT_MS)
        {
            (void)HAL_FDCAN_ReqAbortOfTxBuffer(fdcan, mask);
            return false;
        }
    }
    return (FDCAN1->TXBTO & mask) != 0U;
}


bool bsp_fdcan_receive(fdcan_frame_t *frame)
{
    if (frame == NULL)
    {
        return false;
    }

    uint32_t fill_level = 0;

    HAL_FDCAN_GetRxFifoFillLevel(mx_fdcan1_gethandle(), HAL_FDCAN_RX_FIFO_0, &fill_level);

    if (fill_level == 0)
    {
        return false;
    }

    hal_fdcan_rx_header_t rx_header = {0};

    if (HAL_FDCAN_GetReceivedMessage(mx_fdcan1_gethandle(), HAL_FDCAN_RX_FIFO_0, &rx_header, frame->data) != HAL_OK)
    {
        return false;
    }

    if (rx_header.b.identifier_type != HAL_FDCAN_ID_STANDARD ||
        rx_header.b.frame_type != HAL_FDCAN_FRAME_DATA ||
        rx_header.b.frame_format !=  HAL_FDCAN_HEADER_FRAME_FORMAT_FD_CAN)
    {
        return false;
    }

    frame->id = rx_header.b.identifier;
    frame->len = fdcan_dlc_to_length(rx_header.b.data_length);

    return true;
}
