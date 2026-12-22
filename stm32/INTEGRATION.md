# STM32Cube integration reference

The source in this folder is an example of a transport adapter, not a complete CubeIDE project. It assumes the application has generated the relevant SPI/GPIO initialization and a slave-ready handshake. The C11 codec is independent of HAL and has been tested on the host.

## Proposed lab setup

- Controller: NUCLEO-F767ZI; peripheral: NUCLEO-F103RB.
- SPI full duplex, 8-bit data width, MSB first. Choose the same CPOL/CPHA at both endpoints (start with mode 0), a conservative SCK speed, and software CRC only.
- Connect controller SCK and MOSI to matching peripheral signals, MISO in the reverse direction, controller-managed CS to slave NSS, common ground, and a separate slave-ready GPIO. Confirm alternate pin functions and board voltage compatibility in CubeMX and the board manuals before wiring.
- Controller controls CS; slave uses hardware NSS where supported and configured. Define explicit timeout and recovery behavior at both ends.

## Two-phase exchange

SPI is simultaneous transmit/receive: a slave cannot synthesize a complete response to a request before receiving it. Each logical exchange therefore uses **two** separate 11-byte transactions:

1. Wait until the slave has armed request reception; assert CS, transmit request and read/discard filler; deassert CS.
2. Slave validates the frame and processes it through `slave_process`. In case of corruption it can transmit an invalid filler frame so the master rejects it. Arm response transfer and signal readiness **after** the response buffer is stable.
3. Master waits for the response-ready handshake, asserts CS, clocks 11 filler bytes, receives reply and deasserts CS.
4. Master verifies the response; on error it retries with the same sequence, up to its configured attempt count.

Use a phase-aware handshake or a GPIO edge plus a well-defined idle transition. Do not treat a stale high level as proof of readiness. Master and slave must recover to the request phase after any timeout; board-specific recovery/abort and resynchronization logic is required. The reference `master_port.c` accepts a `wait_ready` callback with an absolute tick deadline, shared across both transfers. It uses HAL polling calls for clarity; an interrupt/DMA version should be evaluated separately.

## Slave integration plan (pseudocode)

```text
while running:
    arm full-duplex receive of exactly FRAME_SIZE bytes (TX filler)
    advertise fresh request-ready
    wait for successful end of request or deadline
    clear ready
    if transfer failed: abort/rearm and resynchronize
    if frame cannot be validated: use all-zero reply
    else: slave_process(state, request, length, reply)
    arm full-duplex transmit of reply (RX discard)
    advertise fresh response-ready
    wait for completion or deadline
    clear ready and return to request phase
```

Serialize requests and preserve the slave state across the two phases. Do not run blocking waits in an interrupt. If adding FreeRTOS, give ownership of the SPI peripheral to one task and pass messages through a queue. Retain the duplicate cache until a subsequent distinct sequence is accepted; a reset erases it.

## Bench validation (not yet executed)

| Check | Evidence to collect |
|---|---|
| Clean exchange | Logic-analyzer captures of both CS assertions, SCK width, MOSI and MISO, and decoded frame bytes |
| Request corruption | CRC rejection and unchanged accepted-command counter |
| ACK corruption / timeout | Same sequence retried; accepted-command counter increments once |
| Stale response / wrong sequence | Rejection despite valid CRC |
| Repeated timeouts | Bounded exit, idle CS/ready, documented recovery |
| Long-running exchange | Sequence wrap and repeatability; measured timing/errors |

This demonstration does not claim automotive safety compliance, real-time guarantees or finished target firmware.

Official references for board/peripheral setup:
- [ST: Getting started with SPI](https://wiki.st.com/stm32mcu/wiki/Getting_started_with_SPI)
- [ST: AN5543 — Guidelines for enhanced SPI communication](https://www.st.com/resource/en/application_note/an5543-guidelines-for-enhanced-spi-communication-on-stm32-mcus-and-mpus-stmicroelectronics.pdf)
- [STM32CubeF7 official firmware package](https://github.com/STMicroelectronics/STM32CubeF7)
