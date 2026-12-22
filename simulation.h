#ifndef SPI_CRC_SIMULATION_H
#define SPI_CRC_SIMULATION_H
#include "protocol.h"

typedef enum { FAULT_NONE, FAULT_REQUEST_BIT, FAULT_RESPONSE_BIT,
               FAULT_DROP_RESPONSE, FAULT_WRONG_SEQUENCE, FAULT_TIMEOUT } fault_t;
typedef struct {
    slave_t slave;
    fault_t fault;
    unsigned fault_budget;
    unsigned exchanges;
} simulated_bus_t;

bool simulated_exchange(void *context, const uint8_t tx[FRAME_SIZE],
                        uint8_t rx[FRAME_SIZE]);
#endif
