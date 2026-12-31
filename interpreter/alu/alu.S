/*
add - xor and unary: temp1 = r[rd], temp2 = r[rs]. MierComputer C is in
SREG from the `out` to the `in`. The tree between them uses only sbrc,
sbrs and rjmp, which keep SREG (0856L).

OPCODE 3 1 0   opcode   instruction   AVR
       0 0 0   0x4      add           clc, adc
       0 0 1   0x5      adc           adc
       0 1 0   0x6      or            or
       0 1 1   0x7      xor           eor
       1 x x   0x8      unary         see below

unary: the sub-op in byte1 (docs/isa.md, 4.5).

sub-op   bit 1 0   AVR
0x00         0 0   ror
0x01         0 1   com
0x02         1 x   neg

Copyright Marc Ketel
SPDX-License-Identifier: Apache-2.0
*/

alu:
    SELECT_RS
    ld temp2, Z
    SELECT_RD
    ld temp1, Z
    out SREG, carry
    sbrc byte0, OPCODE3
    rjmp unary
    sbrc byte0, OPCODE1
    rjmp logic
    sbrs byte0, OPCODE0
    clc // add is adc with C = 0
    adc temp1, temp2
    rjmp alu_done
logic:
    sbrs byte0, OPCODE0
    or temp1, temp2
    sbrc byte0, OPCODE0
    eor temp1, temp2
    rjmp alu_done

unary:
    sbrc byte1, 1
    rjmp negate
    sbrs byte1, 0
    ror temp1
    sbrc byte1, 0
    com temp1
    rjmp alu_done
negate:
    neg temp1
alu_done:
    in carry, SREG
    st Z, temp1
    rjmp fetch
