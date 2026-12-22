#include "simulation.h"
#include <string.h>

bool simulated_exchange(void *context, const uint8_t tx[FRAME_SIZE],
                        uint8_t rx[FRAME_SIZE])
{
    simulated_bus_t *bus = context;
    ++bus->exchanges;
    const fault_t fault = bus->fault_budget ? bus->fault : FAULT_NONE;
    if (bus->fault_budget) --bus->fault_budget;
    if (fault == FAULT_TIMEOUT) return false;
    uint8_t request[FRAME_SIZE];
    memcpy(request, tx, FRAME_SIZE);
    if (fault == FAULT_REQUEST_BIT) request[6] ^= UINT8_C(1);
    if (!slave_process(&bus->slave, request, FRAME_SIZE, rx)) return false;
    if (fault == FAULT_DROP_RESPONSE) return false;
    if (fault == FAULT_RESPONSE_BIT) rx[7] ^= UINT8_C(1);
    if (fault == FAULT_WRONG_SEQUENCE) {
        frame_t response;
        if (frame_decode(rx, FRAME_SIZE, &response) != FRAME_OK) return false;
        ++response.sequence;
        frame_encode(&response, rx);
    }
    return true;
}
