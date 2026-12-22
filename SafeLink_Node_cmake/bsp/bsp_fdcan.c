#include "bsp_fdcan.h"
#include "mx_fdcan1.h"
#include "stm32c5xx_hal_fdcan.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define CAN_STANDARD_ID_MAX 0x7FFU
#define CAN_CLASSIC_MAX_DATA_SIZE 8U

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
    if (HAL_FDCAN_SetFrameFormat(
            mx_fdcan1_gethandle(),
            HAL_FDCAN_FRAME_FORMAT_FD_NO_BRS) != HAL_OK)
    {
        return false;
    }

    return HAL_FDCAN_Start(
        mx_fdcan1_gethandle()
    ) == HAL_OK;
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
    
    return HAL_FDCAN_ReqTransmitMsgFromFIFOQ(mx_fdcan1_gethandle(), &tx_header, tx_data) == HAL_OK;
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