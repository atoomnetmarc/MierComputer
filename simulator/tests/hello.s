; MierComputer program that writes a string to UART_TX, then HALT.
;
; Registers: q0 I/O address, q1 string address, r8 = 1, r9 zero test,
; r10 byte. The string does not cross a 256-byte boundary, so the address
; increment is 8 bits.
;
; Copyright Marc Ketel
; SPDX-License-Identifier: Apache-2.0

	.include "miercomputer.inc"

.equ EEPROM, 0x00800000
.equ IO, 0xFF000000
.equ UART_TX, 0
.equ HALT, 1

start:
	ldi32 q0, IO + UART_TX
	ldi32 q1, EEPROM + string - start
	ldi r8, 1
1:	ld r10, (q1)
	mov r9, r10
	neg r9			; C = (r10 != 0)
	brcc 2f
	st r10, (q0)
	add r4, r8
	br 1b
2:	ldi r0, HALT
	st r10, (q0)

string:
	.asciz "Hello, world!\n"
