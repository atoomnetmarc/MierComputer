/*
br, jalr, lea, ldq and stq, after the dispatch of opcodes 0x8 - 0xF (table
in core/fetch.S).

br: rd is the condition (docs/isa.md, 5.1). pc already holds the address
of br plus 2.

cond   bit 1 0   instruction   taken when
0x0        0 0   br            always
0x1        0 1   brcs          C = 1
0x2        1 0   brcc          C = 0

Copyright Marc Ketel
SPDX-License-Identifier: Apache-2.0
*/

// The condition is rd bits 1-0. Bit 1 inverts C.
#define COND_MASK 0x03
#define COND_INVERT 1

dispatch_8_f:
    sbrc byte0, OPCODE2
    rjmp op_lea
    sbrc byte0, OPCODE1
    rjmp op_jalr
    sbrs byte0, OPCODE0
    rjmp alu

op_br:
    andi byte0, COND_MASK
    breq branch
    mov temp1, carry
    sbrc byte0, COND_INVERT
    com temp1
    sbrs temp1, SREG_C
    rjmp fetch
branch:
    subi pc0, 2
    sbci pc1, 0
    sbci pc2, 0
    lsl byte1
    sbc temp2, temp2 // offset bits 23-8
    add pc0, byte1
    adc pc1, temp2
    adc pc2, temp2
    rjmp jump

op_jalr:
    sbrc byte0, OPCODE0
    rjmp op_lea
    SELECT_RS
    rcall load_quad
    andi addr0, 0xFE
    SELECT_RD
    st Z, pc0
    inc ZL
    st Z, pc1
    inc ZL
    st Z, pc2
    inc ZL
    clr temp2
    st Z, temp2
    mov pc0, addr0
    mov pc1, addr1
    mov pc2, addr2
    rjmp jump

// lea: Q[qd] = Q[qs] + (int8_t)data, with qd in rd bits 3-2 and qs in rd
// bits 1-0 (docs/isa.md, 4.6). C stays in carry, so the add keeps
// MierComputer C. The sum is the address of ldq and stq.
op_lea:
    mov ZL, byte0
    andi ZL, 0x03
    lsl ZL
    lsl ZL
    rcall load_quad
    mov temp1, byte1
    lsl temp1
    sbc temp1, temp1 // data bits 31-8
    add addr0, byte1
    adc addr1, temp1
    adc addr2, temp1
    adc addr3, temp1
    mov ZL, byte0
    andi ZL, 0x0C
    sbrc byte0, OPCODE2
    rjmp op_quad
    st Z, addr0
    inc ZL
    st Z, addr1
    inc ZL
    st Z, addr2
    inc ZL
    st Z, addr3
    rjmp fetch

// ldq and stq: the 4 bytes of Q[qd] at the address in the SRAM, in 1 access
// (docs/isa.md, 6.3). ldq from the EEPROM continues in load_store.S, and stq
// to the EEPROM has no effect.
op_quad:
    sbrc byte0, OPCODE0
    rjmp op_stq
    sbrc addr2, EEPROM_SPACE
    rjmp ld_eeprom
    rcall sram_open
1:  in temp1, PIND
    sbi PORTD, CLK
    out PORTD, zero
    swap temp1
    in temp2, PIND
    sbi PORTD, CLK
    out PORTD, zero
    or temp1, temp2
    st Z, temp1
    inc ZL
    mov temp1, ZL
    andi temp1, 3
    brne 1b
    rjmp resume

op_stq:
    sbrc addr2, EEPROM_SPACE
    rjmp fetch
    clc
    rcall sram_start
1:  ld temp1, Z
    SQI_BYTE temp1
    inc ZL
    mov temp1, ZL
    andi temp1, 3
    brne 1b
    SRAM_WRITE_END
    rjmp resume
