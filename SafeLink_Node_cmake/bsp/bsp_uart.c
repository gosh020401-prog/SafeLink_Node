#include "bsp_uart.h"
#include "mx_usart2.h"
#include "stm32c5xx_hal_uart.h"
#include <stdint.h>
#include "ring_buffer.h"

#define UART_RX_BUFFER_SIZE 64

static uint8_t rx_buffer[UART_RX_BUFFER_SIZE];
static volatile uint32_t rx_overflow_count = 0;
static ring_buffer_t rx_ring;
static hal_uart_handle_t *rx_uart;

#if SAFELINK_PI_GPIO_UART
static hal_uart_handle_t pi_uart;
static hal_dma_handle_t pi_uart_rx_dma;
static volatile bool pi_rx_restart_pending;

static bool init_pi_uart(void)
{
    const hal_gpio_config_t gpio_config = {
        .mode = HAL_GPIO_MODE_ALTERNATE,
        .output_type = HAL_GPIO_OUTPUT_PUSHPULL,
        .pull = HAL_GPIO_PULL_UP,
        .speed = HAL_GPIO_SPEED_FREQ_LOW,
        .alternate = HAL_GPIO_AF_4,
    };
    const hal_uart_config_t uart_config = {
        .baud_rate = 115200,
        .clock_prescaler = HAL_UART_PRESCALER_DIV1,
        .word_length = HAL_UART_WORD_LENGTH_8_BIT,
        .stop_bits = HAL_UART_STOP_BIT_1,
        .parity = HAL_UART_PARITY_NONE,
        .direction = HAL_UART_DIRECTION_TX_RX,
        .hw_flow_ctl = HAL_UART_HW_CONTROL_NONE,
        .oversampling = HAL_UART_OVERSAMPLING_16,
        .one_bit_sampling = HAL_UART_ONE_BIT_SAMPLE_DISABLE,
    };
    const hal_dma_direct_xfer_config_t dma_config = {
        .request = HAL_LPDMA1_REQUEST_USART1_RX,
        .direction = HAL_DMA_DIRECTION_PERIPH_TO_MEMORY,
        .src_inc = HAL_DMA_SRC_ADDR_FIXED,
        .dest_inc = HAL_DMA_DEST_ADDR_INCREMENTED,
        .src_data_width = HAL_DMA_SRC_DATA_WIDTH_BYTE,
        .dest_data_width = HAL_DMA_DEST_DATA_WIDTH_BYTE,
        .priority = HAL_DMA_PRIORITY_LOW_WEIGHT_LOW,
    };

    HAL_RCC_GPIOB_EnableClock();
    HAL_RCC_USART1_EnableClock();
    HAL_RCC_LPDMA1_EnableClock();

    /* PB14: USART1 TX (CN10-28). PB15: USART1 RX (CN10-26). */
    if (HAL_GPIO_Init(HAL_GPIOB, HAL_GPIO_PIN_14 | HAL_GPIO_PIN_15, &gpio_config) != HAL_OK ||
        HAL_RCC_USART1_SetKernelClkSource(HAL_RCC_USART1_CLK_SRC_PCLK2) != HAL_OK ||
        HAL_UART_Init(&pi_uart, HAL_UART1) != HAL_OK ||
        HAL_UART_SetConfig(&pi_uart, &uart_config) != HAL_OK ||
        HAL_DMA_Init(&pi_uart_rx_dma, HAL_LPDMA1_CH1) != HAL_OK ||
        HAL_DMA_SetConfigPeriphDirectXfer(&pi_uart_rx_dma, &dma_config) != HAL_OK ||
        HAL_UART_SetRxDMA(&pi_uart, &pi_uart_rx_dma) != HAL_OK)
    {
        return false;
    }

    HAL_CORTEX_NVIC_SetPriority(USART1_IRQn, HAL_CORTEX_NVIC_PREEMP_PRIORITY_2,
                                HAL_CORTEX_NVIC_SUB_PRIORITY_0);
    HAL_CORTEX_NVIC_SetPriority(LPDMA1_CH1_IRQn, HAL_CORTEX_NVIC_PREEMP_PRIORITY_2,
                                HAL_CORTEX_NVIC_SUB_PRIORITY_0);
    HAL_CORTEX_NVIC_EnableIRQ(USART1_IRQn);
    HAL_CORTEX_NVIC_EnableIRQ(LPDMA1_CH1_IRQn);
    return true;
}

void USART1_IRQHandler(void)
{
    HAL_UART_IRQHandler(&pi_uart);
}

void LPDMA1_CH1_IRQHandler(void)
{
    HAL_DMA_IRQHandler(&pi_uart_rx_dma);
}
#endif

bool bsp_uart_init(void)
{
    ring_buffer_init(&rx_ring);

    /* Only one transport feeds the Pi packet parser in each build. */
#if SAFELINK_PI_GPIO_UART
    if (!init_pi_uart())
    {
        return false;
    }
    rx_uart = &pi_uart;
#else
    rx_uart = mx_usart2_uart_gethandle();
#endif

    return bsp_uart_dma_start();
}

bool bsp_uart_read_byte(uint8_t *data)
{
#if SAFELINK_PI_GPIO_UART
    if (pi_rx_restart_pending &&
        HAL_UART_GetRxState(&pi_uart) == HAL_UART_RX_STATE_IDLE &&
        HAL_GPIO_ReadPin(HAL_GPIOB, HAL_GPIO_PIN_15) == HAL_GPIO_PIN_SET)
    {
        /* The HAL has stopped RX DMA. Discard the stale byte before rearming. */
        pi_rx_restart_pending = false;
        USART1->RQR = USART_RQR_RXFRQ;
        USART1->ICR = USART_ICR_PECF | USART_ICR_FECF | USART_ICR_NECF | USART_ICR_ORECF;
        if (!bsp_uart_dma_start())
        {
            pi_rx_restart_pending = true;
        }
    }
#endif
    return ring_buffer_pop(&rx_ring, data);
}

bool bsp_uart_send(const void *data, uint32_t size, uint32_t timeout)
{
    bool vcp_sent = HAL_UART_Transmit(mx_usart2_uart_gethandle(), data, size, timeout) == HAL_OK;
#if SAFELINK_PI_GPIO_UART
    bool pi_sent = HAL_UART_Transmit(&pi_uart, data, size, timeout) == HAL_OK;
    return vcp_sent && pi_sent;
#else
    return vcp_sent;
#endif
}

bool bsp_uart_dma_start(void)
{
    return HAL_UART_ReceiveToIdle_DMA(rx_uart, rx_buffer, sizeof(rx_buffer)) == HAL_OK;
}

void HAL_UART_RxCpltCallback(hal_uart_handle_t *huart, uint32_t size_byte, hal_uart_rx_event_types_t rx_event)
{
    (void)rx_event;
    if (huart == rx_uart)
    {
        for (uint32_t i = 0; i < size_byte; i++)
        {
            if (!ring_buffer_push(&rx_ring, rx_buffer[i]))
            {
                rx_overflow_count++;
            }
        }
#if SAFELINK_PI_GPIO_UART
        if (!bsp_uart_dma_start())
        {
            pi_rx_restart_pending = true;
        }
#else
        bsp_uart_dma_start();
#endif
    }
}

#if SAFELINK_PI_GPIO_UART
void HAL_UART_ErrorCallback(hal_uart_handle_t *huart)
{
    if (huart == &pi_uart)
    {
        /* Restart from the main loop after the IRQ and DMA abort have finished. */
        pi_rx_restart_pending = true;
    }
}
#endif
