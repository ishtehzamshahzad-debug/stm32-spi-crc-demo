/*
 * STM32Cube HAL integration example. Add to a generated STM32 application
 * with protocol.c and protocol.h. This is not a standalone board firmware.
 */
#include "main.h"
#include "protocol.h"
#include <string.h>

typedef struct {
    SPI_HandleTypeDef *spi;
    GPIO_TypeDef *chip_select_port;
    uint16_t chip_select_pin;
    /* Board code waits for a new slave-ready handshake for this phase.
     * Must use the passed absolute deadline and return false on expiry. */
    bool (*wait_ready)(void *context, unsigned phase, uint32_t deadline_ms);
    void *ready_context;
    uint32_t budget_ms;
} stm32_master_port_t;

/* A budget shorter than 2^31 ms is required. Tick subtraction handles wrap. */
static uint32_t remaining(uint32_t deadline_ms)
{
    const uint32_t delta = deadline_ms - HAL_GetTick();
    return delta < UINT32_C(0x80000000) ? delta : 0U;
}

static bool transfer(stm32_master_port_t *port, uint8_t tx[FRAME_SIZE],
                     uint8_t rx[FRAME_SIZE], unsigned phase, uint32_t deadline)
{
    if (!port->wait_ready(port->ready_context, phase, deadline)) return false;
    const uint32_t timeout = remaining(deadline);
    if (!timeout) return false;
    HAL_GPIO_WritePin(port->chip_select_port, port->chip_select_pin, GPIO_PIN_RESET);
    const HAL_StatusTypeDef status =
        HAL_SPI_TransmitReceive(port->spi, tx, rx, (uint16_t)FRAME_SIZE, timeout);
    HAL_GPIO_WritePin(port->chip_select_port, port->chip_select_pin, GPIO_PIN_SET);
    return status == HAL_OK;
}

bool stm32_exchange(void *context, const uint8_t request[FRAME_SIZE],
                    uint8_t response[FRAME_SIZE])
{
    stm32_master_port_t *port = context;
    if (!port || !port->spi || !port->chip_select_port || !port->wait_ready ||
        port->budget_ms == 0 || port->budget_ms >= UINT32_C(0x80000000)) return false;

    const uint32_t deadline = HAL_GetTick() + port->budget_ms;
    uint8_t tx[FRAME_SIZE], discard[FRAME_SIZE];
    memcpy(tx, request, FRAME_SIZE);
    if (!transfer(port, tx, discard, 0, deadline)) return false;
    memset(tx, 0, FRAME_SIZE);
    return transfer(port, tx, response, 1, deadline);
}
