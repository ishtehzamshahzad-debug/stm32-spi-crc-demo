#include "protocol.h"

uint16_t crc16_ccitt_false(const uint8_t *bytes, size_t length)
{
    uint16_t crc = UINT16_C(0xFFFF);
    for (size_t i = 0; i < length; ++i) {
        crc ^= (uint16_t)((uint16_t)bytes[i] << 8);
        for (unsigned bit = 0; bit < 8; ++bit) {
            const bool high = (crc & UINT16_C(0x8000)) != 0;
            crc = (uint16_t)(crc << 1);
            if (high) crc ^= UINT16_C(0x1021);
        }
    }
    return crc;
}

void frame_encode(const frame_t *frame, uint8_t out[FRAME_SIZE])
{
    out[0] = frame->kind;
    out[1] = PROTOCOL_VERSION;
    out[2] = (uint8_t)(frame->sequence >> 8);
    out[3] = (uint8_t)frame->sequence;
    out[4] = frame->status;
    out[5] = (uint8_t)(frame->counter >> 24);
    out[6] = (uint8_t)(frame->counter >> 16);
    out[7] = (uint8_t)(frame->counter >> 8);
    out[8] = (uint8_t)frame->counter;
    const uint16_t crc = crc16_ccitt_false(out, 9);
    out[9] = (uint8_t)(crc >> 8);
    out[10] = (uint8_t)crc;
}

frame_result_t frame_decode(const uint8_t *bytes, size_t length, frame_t *out)
{
    if (!bytes || !out || length != FRAME_SIZE) return FRAME_LENGTH;
    if ((bytes[0] != REQUEST && bytes[0] != RESPONSE) ||
        bytes[1] != PROTOCOL_VERSION) return FRAME_HEADER;
    const uint16_t received = (uint16_t)(((uint16_t)bytes[9] << 8) | bytes[10]);
    if (received != crc16_ccitt_false(bytes, 9)) return FRAME_CRC;
    if ((bytes[0] == REQUEST && bytes[4] != STATUS_OK) ||
        (bytes[0] == RESPONSE && bytes[4] > STATUS_CONFLICT)) return FRAME_HEADER;
    const frame_t decoded = {
        .kind = bytes[0],
        .sequence = (uint16_t)(((uint16_t)bytes[2] << 8) | bytes[3]),
        .status = bytes[4],
        .counter = ((uint32_t)bytes[5] << 24) | ((uint32_t)bytes[6] << 16) |
                   ((uint32_t)bytes[7] << 8) | (uint32_t)bytes[8]
    };
    *out = decoded;
    return FRAME_OK;
}

bool slave_process(slave_t *slave, const uint8_t *request, size_t length,
                   uint8_t response[FRAME_SIZE])
{
    frame_t in;
    if (!slave || !response || frame_decode(request, length, &in) != FRAME_OK ||
        in.kind != REQUEST) return false;

    frame_t reply = { RESPONSE, in.sequence, STATUS_OK, in.counter };
    if (slave->have_last && in.sequence == slave->last_sequence) {
        if (in.counter != slave->last_counter) reply.status = STATUS_CONFLICT;
    } else {
        slave->have_last = true;
        slave->last_sequence = in.sequence;
        slave->last_counter = in.counter;
        ++slave->accepted_commands;
    }
    frame_encode(&reply, response);
    return true;
}

master_result_t master_send(exchange_fn exchange, void *context,
                           uint16_t sequence, uint32_t counter,
                           unsigned max_attempts, unsigned *attempt_count)
{
    if (attempt_count) *attempt_count = 0;
    if (!exchange || max_attempts == 0) return MASTER_ARGUMENT;
    uint8_t tx[FRAME_SIZE], rx[FRAME_SIZE];
    const frame_t request = { REQUEST, sequence, STATUS_OK, counter };
    frame_encode(&request, tx);
    master_result_t last = MASTER_TIMEOUT;

    for (unsigned i = 0; i < max_attempts; ++i) {
        if (attempt_count) *attempt_count = i + 1U;
        if (!exchange(context, tx, rx)) {
            last = MASTER_TIMEOUT;
            continue;
        }
        frame_t reply;
        if (frame_decode(rx, FRAME_SIZE, &reply) != FRAME_OK ||
            reply.kind != RESPONSE || reply.sequence != sequence ||
            reply.counter != counter) {
            last = MASTER_BAD_RESPONSE;
            continue;
        }
        return reply.status == STATUS_OK ? MASTER_OK : MASTER_REMOTE_ERROR;
    }
    return last;
}
