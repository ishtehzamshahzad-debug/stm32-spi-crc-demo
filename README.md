# STM32 SPI/CRC-16: reliable request–response protocol

**Engineering practice project · C11 · embedded communication · verification**

A hardware-independent implementation of a master/slave counter exchange intended for an STM32 Nucleo lab. It models communication failures and verifies that a retried command is accepted only once. The portable core and simulated bus are tested on a desktop compiler; an STM32Cube HAL master adapter is provided as a reference, **not as flashed or hardware-validated firmware**.

## Architecture

```mermaid
flowchart LR
    A[Master: bounded retries] --> B[Frame encoder + CRC]
    B --> C[Transport interface]
    C --> D[Slave: decode and validate]
    D --> E[Counter / duplicate detection]
    E --> F[Response encoder + CRC]
    F --> C
    C --> G[Master: validate ACK]
```

| File | Responsibility |
|---|---|
| protocol.h / protocol.c | Endian-explicit codec, CRC, command processing and retry state machine |
| simulation.h / simulation.c | Deterministic transport and fault injection |
| demo.c | Lost-ACK scenario |
| test_protocol.c | Automated unit and integration test scenarios |
| stm32/master_port.c | Reference STM32Cube HAL master transport adapter |
| stm32/INTEGRATION.md | Hardware integration checklist and limitations |

## Wire protocol

All frames are exactly 11 bytes, with big-endian integers. CRC-16/CCITT-FALSE: polynomial 0x1021, initial 0xFFFF, no reflection or final XOR; CRC is calculated over bytes 0–8 and appended high byte first.

| Offset | Size | Meaning |
|---|---:|---|
| 0 | 1 | Kind: 0xAA = request; 0x55 = response |
| 1 | 1 | Protocol version (1) |
| 2 | 2 | Transaction sequence |
| 4 | 1 | Status: 0 = success; 1 = conflicting duplicate (response only) |
| 5 | 4 | Counter |
| 9 | 2 | CRC |

- The master sends a request and verifies CRC, type, sequence and echoed counter on the response.
- A missing or malformed response triggers a bounded retry with the **same** transaction sequence.
- The slave stores the last accepted sequence and payload. Repeating the same request returns an ACK without repeating the command. A conflicting payload using that sequence is rejected.
- The protocol assumes a single in-flight command per slave; the master advances the sequence following success. This is a one-entry duplicate cache, not persistent exactly-once delivery or a general out-of-order protocol.
- CRC detects accidental errors, not malicious tampering. It is not authentication.

## Build and run

Requires a C11 compiler and Make. No board, SDK, network or third-party dependency is needed for the simulated version.

```sh
make test
make demo
```

Or with GCC directly:

```sh
gcc -std=c11 -Wall -Wextra -Wpedantic -Werror protocol.c simulation.c test_protocol.c -o test_protocol
./test_protocol
gcc -std=c11 -Wall -Wextra -Wpedantic -Werror protocol.c simulation.c demo.c -o demo
./demo
```

## Verified results

```text
12 test scenarios passed; all 88 single-bit corruptions rejected.
Result: ACK | attempts: 2 | accepted commands: 1
```

The test confirms the published CRC check vector (123456789 → 0x29B1), frame layout, length rejection, every one-bit error in a representative 11-byte request, normal exchange, five transient failure/retry cases, exhausted retries, duplicate conflict, and sequence rollover.

| Fault injected | Expected outcome |
|---|---|
| Bit flip in request | Reject invalid request; no state change; retry |
| Bit flip in response | Master rejects invalid ACK; retry; duplicate not re-executed |
| Missing response | Master retries; duplicate not re-executed |
| Valid-CRC but wrong sequence | Master rejects stale/mismatched ACK |
| Timeout | Bounded retry; return error after budget exhausted |

## STM32 hardware next steps

See [integration notes](stm32/INTEGRATION.md). Target boards: NUCLEO-F767ZI and NUCLEO-F103RB; port the portable protocol with STM32CubeIDE-generated GPIO/SPI setup. The first bench milestone is to capture a clean request and response using a logic analyzer, then deliberately corrupt one frame in software and verify duplicate handling.

This is an independently prepared, AI-assisted portfolio/learning implementation using synthetic data. It contains no employer code, proprietary payloads or claims of production deployment. Hardware wiring, target compilation, signal timing and long-run reliability remain to be verified on the boards.
