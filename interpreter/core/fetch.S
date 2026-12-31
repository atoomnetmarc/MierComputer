/*
Step 5 of the power-up sequence, the fetch loop, the dispatch on the
opcode bits, and mov and ldi. The dispatch is a tree of bit tests, because
the AT90S1200 has no ijmp.

OPCODE 3 2 1 0   opcode      instruction   handler
       0 0 0 0   0x0         ldi           op_ldi
       0 0 0 1   0x1         mov           op_mov
       0 0 1 x   0x2 - 0x3   ld, st        load_store
       0 1 x x   0x4 - 0x7   add - xor     alu
       1 x 0 0   0x8         unary         alu, from dispatch_8_f
       1 x 0 1   0x9         br            op_br, from dispatch_8_f
       1 x 1 0   0xA         jalr          op_jalr, from dispatch_8_f
       1 0 1 1   0xB         lea           op_lea, from op_jalr
       1 1 x 0   0xC         ldq           op_quad, from op_lea
       1 1 x 1   0xD         stq           op_quad, from op_lea

The reserved opcodes 0xE and 0xF decode as ldq and stq.

Between two instructions, the read stream of the memory that pc selects is
open at pc. The SRAM stream has its next nibble on the bus. The EEPROM
stream waits with the clock low.

Copyright Marc Ketel
SPDX-License-Identifier: Apache-2.0
*/

// Copies pc to the memory address.
.macro ADDR_FROM_PC
    mov addr0, pc0
    mov addr1, pc1
    mov addr2, pc2
.endm

    // Step 5: pc is the reset vector 0x00800000 (docs/isa.md, A.3).
    clr pc0
    clr pc1
    ldi pc2, 0x80

    // UART: buffer empty, UART_STATUS 0, receiver idle. Timer/Counter0
    // counts CK (0838H, page 22, Table 5 "Clock 0 Prescale Select").
    clr rx_head
    clr rx_tail
    clr uart_status
    clr rx_ticks
    ldi temp2, _BV(CS00)
    out TCCR0, temp2

// Continues at pc: opens the read stream of its memory. After an access to
// the SRAM, `resume` opens the SRAM stream again; the EEPROM stream is
// still open, because SRAM CS holds the EEPROM.
jump_eeprom:
    rcall eeprom_open
    rjmp fetch
resume:
    sbrs pc2, EEPROM_SPACE
    rjmp jump
    rcall sram_deselect
    rjmp fetch
jump:
    ADDR_FROM_PC
    sbrc pc2, EEPROM_SPACE
    rjmp jump_eeprom
    rcall sram_open

// Reads the instruction at pc into byte0 and byte1 and adds 2 to pc.
// EEPROM_SPACE selects the stream. A start bit on RX first receives the
// frame; eeprom_next also tests RX before each byte.
// tests/test_firmware.c finds the global symbol: a host sends bytes once
// the interpreter fetches.
    .global fetch
fetch:
    sbis PINB, RX
    rjmp uart_rx_start
    sbrc pc2, EEPROM_SPACE
    rjmp fetch_eeprom

    // 4 nibbles of the SRAM stream. Each instruction from the SRAM runs
    // this code, so addr0 holds the rising edge: `out` takes 1 cycle and
    // `sbi` 2 (0856L). PIND bits 7-4 are 0: the clock and both CS are low,
    // and bit 7 has no pin. That bit 7 reads 0 on hardware is unverified.
    ldi addr0, _BV(CLK)
    in byte0, PIND
    out PORTD, addr0
    out PORTD, zero
    swap byte0
    in temp1, PIND
    out PORTD, addr0
    out PORTD, zero
    or byte0, temp1
    in byte1, PIND
    out PORTD, addr0
    out PORTD, zero
    swap byte1
    in temp1, PIND
    out PORTD, addr0
    out PORTD, zero
    or byte1, temp1
// simulator/tools/bench.c finds the global symbol: each instruction passes it
// once.
    .global fetched
fetched:
    subi pc0, lo8(-2)
    sbci pc1, hi8(-2)
    sbci pc2, hlo8(-2)

    // Dispatch, see the table at the top.
    sbrc byte0, OPCODE3
    rjmp dispatch_8_f
    sbrc byte0, OPCODE2
    rjmp alu
    sbrc byte0, OPCODE1
    rjmp load_store
    sbrs byte0, OPCODE0
    rjmp op_ldi

op_mov:
    SELECT_RS
    ld byte1, Z
op_ldi:
    SELECT_RD
    st Z, byte1
    rjmp fetch

fetch_eeprom:
    rcall eeprom_next
    mov byte0, temp1
    rcall eeprom_next
    mov byte1, temp1
    rjmp fetched
