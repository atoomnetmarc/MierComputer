/*
MierComputer interpreter for the AT90S1200: the register names and the
parts in flash order. The power-up sequence starts at the reset vector
and runs into core/fetch.S.

The AT90S1200 has no SRAM, so all state is in registers:

r0 - r15    MierComputer r0 - r15; Z equal to the number reaches them
            (0838H, page 6, "General Purpose Register File")
r16, r17    byte0 and byte1 of the instruction, or tx_bits and tx_ticks
r18         carry
r19, r20    temporaries, rx_bits, addr3
r21 - r23   pc bits 23-0
r24, r25    rx_head, rx_tail
r26 - r28   addr0 - addr2, the memory address
r29         uart_status
r30         ZL
r31         rx_ticks or bit_count, 0 between them

Copyright Marc Ketel
SPDX-License-Identifier: Apache-2.0
*/

#include "platform/defs.inc"

#define carry r18 // MierComputer C (saved SREG)
#define pc0 r21 // pc bits 7-0
#define pc1 r22 // pc bits 15-8
#define pc2 r23 // pc bits 23-16
#define rx_head r24 // UART receive buffer head
#define rx_tail r25 // UART receive buffer tail
#define uart_status r29 // UART_STATUS
#define addr3 r20 // address bits 31-24
#define tx_bits r16 // UART TX shift register
#define tx_ticks r17 // UART TX ticks left
#define rx_bits r19 // UART RX shift register
#define rx_ticks r31 // UART RX ticks left to the stop bit centre

// Opcode bits 3-0 in byte0 bits 7-4 (docs/isa.md, 2.1).
#define OPCODE3 7
#define OPCODE2 6
#define OPCODE1 5
#define OPCODE0 4

// rd in byte0 bits 3-0 (docs/isa.md, 2).
#define RD_MASK 0x0F

// Points Z at r[rd].
.macro SELECT_RD
    mov ZL, byte0
    andi ZL, RD_MASK
.endm

// Points Z at r[rs], or at the first register of quad qs.
.macro SELECT_RS
    mov ZL, byte1
.endm

// Address bit 23 in pc2 and addr2 selects the EEPROM. Address bits 31-24
// in addr3 select I/O, tested on bit 31 (docs/isa.md, A.1).
#define EEPROM_SPACE 7
#define IO_SPACE 7

#include "memory/power_up.inc"
#include "core/fetch.S"
#include "control/branch.S"
#include "load_store/load_store.S"
#include "uart/uart.inc"
#include "uart/rx_buffer.S"
#include "uart/tick_loop.S"
#include "alu/alu.S"
#include "load_store/load_quad.S"
#include "memory/stream.inc"
#include "memory/memory.inc"
