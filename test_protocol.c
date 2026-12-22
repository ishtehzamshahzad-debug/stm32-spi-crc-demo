#include "simulation.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void test_crc_vector(void)
{
    assert(crc16_ccitt_false((const uint8_t *)"123456789", 9) == 0x29B1);
}
static void test_frame(void)
{
    const frame_t in = { REQUEST, 0xABCD, STATUS_OK, UINT32_C(0x01234567) };
    uint8_t bytes[FRAME_SIZE];
    frame_t out = {0};
    frame_encode(&in, bytes);
    assert(bytes[0] == 0xAA && bytes[2] == 0xAB && bytes[3] == 0xCD);
    assert(bytes[5] == 0x01 && bytes[8] == 0x67);
    assert(frame_decode(bytes, sizeof bytes, &out) == FRAME_OK);
    assert(out.kind == in.kind && out.sequence == in.sequence &&
           out.counter == in.counter && out.status == in.status);
}
static void test_lengths(void)
{
    frame_t out = { RESPONSE, 8, STATUS_OK, 99 };
    const uint8_t bytes[FRAME_SIZE + 1] = {0};
    for (size_t n = 0; n < FRAME_SIZE; ++n)
        assert(frame_decode(bytes, n, &out) == FRAME_LENGTH);
    assert(frame_decode(bytes, sizeof bytes, &out) == FRAME_LENGTH);
    assert(frame_decode(NULL, FRAME_SIZE, &out) == FRAME_LENGTH);
    assert(frame_decode(bytes, FRAME_SIZE, NULL) == FRAME_LENGTH);
    assert(out.counter == 99);
}
static void test_single_bit_errors(void)
{
    const frame_t frame = { REQUEST, 5, STATUS_OK, 777 };
    uint8_t bytes[FRAME_SIZE], copy[FRAME_SIZE];
    frame_t out;
    frame_encode(&frame, bytes);
    for (size_t index = 0; index < FRAME_SIZE; ++index) {
        for (unsigned bit = 0; bit < 8; ++bit) {
            memcpy(copy, bytes, sizeof copy);
            copy[index] ^= (uint8_t)(1U << bit);
            assert(frame_decode(copy, sizeof copy, &out) != FRAME_OK);
        }
    }
}
static void test_valid(void)
{
    simulated_bus_t bus = {0};
    unsigned attempts;
    assert(master_send(simulated_exchange, &bus, 1, 123, 3, &attempts) == MASTER_OK);
    assert(attempts == 1 && bus.slave.accepted_commands == 1);
}
static void test_retry(fault_t fault)
{
    simulated_bus_t bus = { .fault = fault, .fault_budget = 1 };
    unsigned attempts;
    assert(master_send(simulated_exchange, &bus, 42, 123, 3, &attempts) == MASTER_OK);
    assert(attempts == 2 && bus.slave.accepted_commands == 1);
}
static void test_exhaustion(void)
{
    simulated_bus_t bus = { .fault = FAULT_TIMEOUT, .fault_budget = 3 };
    unsigned attempts;
    assert(master_send(simulated_exchange, &bus, 7, 0, 3, &attempts) == MASTER_TIMEOUT);
    assert(attempts == 3 && bus.slave.accepted_commands == 0);
    bus.fault = FAULT_RESPONSE_BIT;
    bus.fault_budget = 3;
    assert(master_send(simulated_exchange, &bus, 7, 0, 3, &attempts) == MASTER_BAD_RESPONSE);
    assert(bus.slave.accepted_commands == 1 && attempts == 3);
}
static void test_conflict_and_wrap(void)
{
    simulated_bus_t bus = {0};
    assert(master_send(simulated_exchange, &bus, UINT16_MAX, 11, 3, NULL) == MASTER_OK);
    assert(master_send(simulated_exchange, &bus, UINT16_MAX, 11, 3, NULL) == MASTER_OK);
    assert(master_send(simulated_exchange, &bus, UINT16_MAX, 12, 3, NULL) ==
           MASTER_REMOTE_ERROR);
    assert(bus.slave.accepted_commands == 1);
    assert(master_send(simulated_exchange, &bus, 0, 12, 3, NULL) == MASTER_OK);
    assert(bus.slave.accepted_commands == 2);
    assert(master_send(simulated_exchange, &bus, 0, 12, 0, NULL) == MASTER_ARGUMENT);
}
int main(void)
{
    test_crc_vector();
    test_frame();
    test_lengths();
    test_single_bit_errors();
    test_valid();
    test_retry(FAULT_REQUEST_BIT);
    test_retry(FAULT_RESPONSE_BIT);
    test_retry(FAULT_DROP_RESPONSE);
    test_retry(FAULT_WRONG_SEQUENCE);
    test_retry(FAULT_TIMEOUT);
    test_exhaustion();
    test_conflict_and_wrap();
    puts("12 test scenarios passed; all 88 single-bit corruptions rejected.");
    return 0;
}
