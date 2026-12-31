; Measures the interpreter without the compiler: a loop with a fixed mix of
; 21 instructions, in the EEPROM, or in the SRAM with `--defsym SRAM=1`.
; tools/bench.c counts from the first byte to UART_TX to the last one.
;
; Copyright Marc Ketel
; SPDX-License-Identifier: Apache-2.0

	.include "miercomputer.inc"

.equ UART_TX, 0xFF000000
.equ HALT, 0xFF000001
.equ DATA, 0x00002000
.equ PASSES, 2048

.ifdef SRAM
.equ RUN, 0x00001000
.else
.equ RUN, 0x00800000 + (code - start)
.endif

start:
.ifdef SRAM
	; Copies the code to RUN. r12 counts up to 0.
	ldi32 q0, 0x00800000 + (code - start)
	ldi32 q1, RUN
	ldi r12, code - code_end
	ldi r13, 1
	ldi r14, 0
copy:
	ld r15, q0
	st r15, q1
	add r0, r13
	adc r1, r14
	add r4, r13
	add r12, r13
	brcc copy
	ldi32 q2, RUN
	jalr q1, q2
.endif

code:
	ldi32 q2, UART_TX
	ldi r0, '>'
	st r0, q2
	ldi32 q2, DATA
	ldi32 q3, RUN + (target - code)
	ldi r2, -PASSES
	ldi r3, -PASSES >> 8
loop:
	ldi r0, 0x12
	ldi r1, 0x34
	mov r4, r0
	mov r5, r1
	st r4, q2
	ld r6, q2
	add r4, r6
	adc r5, r6
	or r6, r4
	xor r7, r5
	com r6
	neg r7
	st r6, q2
	ld r7, q2
	br next
next:
	jalr q1, q3
target:
	; r3:r2 counts up to 0.
	ldi r0, 1
	ldi r1, 0
	add r2, r0
	adc r3, r1
	brcc loop

	ldi32 q2, UART_TX
	ldi r0, '\n'
	st r0, q2
	ldi32 q2, HALT
	st r0, q2
code_end:
