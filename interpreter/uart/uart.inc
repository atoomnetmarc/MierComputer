/*
UART definitions: 9600 baud 8N1, in software, without flow control.

The interpreter tests RX for a start bit at least every quarter bit, 312
cycles: between two instructions, before each byte from the EEPROM and in
each tick. simulator/tests/test_firmware.c checks this. A start bit pauses
the MierComputer program until the frame is in the ring buffer. The
interpreter receives a frame also when the buffer is full, because a later
data bit of a skipped frame looks like a start bit.

Copyright Marc Ketel
SPDX-License-Identifier: Apache-2.0
*/

// 8 ticks per bit at 9600 baud. The tick in cycles at 12 MHz: a bit of 1248
// cycles, an error of 0.16%.
#define TICKS_PER_BIT 8
#define TICK 156

// Ticks from the start bit edge to the stop bit centre: 9.5 bits.
#define FRAME_TICKS (19 * TICKS_PER_BIT / 2)

// The receive ring buffer in SRAM (docs/isa.md, A.1).
#define RING 0x01FF00

// UART_STATUS bits in uart_status (docs/isa.md, A.2).
#define RX_AVAILABLE 0 // the buffer is not empty
#define RX_OVERRUN 1 // a received byte is lost

// Sets the memory address to the ring buffer entry at \index.
.macro RING_ADDR index
    mov addr0, \index
    ldi addr1, hi8(RING)
    ldi addr2, hlo8(RING)
.endm
