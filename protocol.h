#ifndef SPI_CRC_PROTOCOL_H
#define SPI_CRC_PROTOCOL_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { FRAME_SIZE = 11, PROTOCOL_VERSION = 1 };
enum { REQUEST = 0xAA, RESPONSE = 0x55, STATUS_OK = 0, STATUS_CONFLICT = 1 };
typedef enum { FRAME_OK, FRAME_LENGTH, FRAME_HEADER, FRAME_CRC } frame_result_t;

typedef struct {
    uint8_t kind;
    uint16_t sequence;
    uint8_t status;
    uint32_t counter;
} frame_t;

typedef struct {
    bool have_last;
    uint16_t last_sequence;
    uint32_t last_counter;
    uint32_t accepted_commands;
} slave_t;

/* A transport performs one request/response exchange. False means no response.
 * It must impose a finite deadline, and synchronize both SPI transactions. */
typedef bool (*exchange_fn)(void *context, const uint8_t tx[FRAME_SIZE],
                           uint8_t rx[FRAME_SIZE]);

typedef enum { MASTER_OK, MASTER_TIMEOUT, MASTER_BAD_RESPONSE,
               MASTER_REMOTE_ERROR, MASTER_ARGUMENT } master_result_t;

uint16_t crc16_ccitt_false(const uint8_t *bytes, size_t length);
void frame_encode(const frame_t *frame, uint8_t out[FRAME_SIZE]);
frame_result_t frame_decode(const uint8_t *bytes, size_t length, frame_t *out);
bool slave_process(slave_t *slave, const uint8_t *request, size_t length,
                   uint8_t response[FRAME_SIZE]);
master_result_t master_send(exchange_fn exchange, void *context,
                           uint16_t sequence, uint32_t counter,
                           unsigned max_attempts, unsigned *attempt_count);
#endif
