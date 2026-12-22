#include "simulation.h"
#include <inttypes.h>
#include <stdio.h>

int main(void)
{
    simulated_bus_t bus = { .fault = FAULT_DROP_RESPONSE, .fault_budget = 1 };
    unsigned attempts;
    const master_result_t status =
        master_send(simulated_exchange, &bus, 42, 123456, 3, &attempts);
    printf("Result: %s | attempts: %u | accepted commands: %" PRIu32 "\n",
           status == MASTER_OK ? "ACK" : "ERROR", attempts,
           bus.slave.accepted_commands);
    return status == MASTER_OK && bus.slave.accepted_commands == 1 ? 0 : 1;
}
