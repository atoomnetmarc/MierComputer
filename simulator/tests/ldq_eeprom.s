; MierComputer program that follows a chain of 2 pointers in the EEPROM with
; ldq q0, q0, while the host sends bytes. A start bit ends the EEPROM read,
; and the interpreter then runs the ldq again: q0 must still hold the
; address. tests/test_firmware.c writes the pointers and checks q0.
;
; Registers: q0 pointer, q1 I/O address or result pointer, r8 and r9
; counter, r10 = 1, r11 = 0.
;
; Copyright Marc Ketel
; SPDX-License-Identifier: Apache-2.0

	.include "miercomputer.inc"

.equ CHAIN, 0x00800FF1
.equ RESULTS, 0x00000100
.equ PASSES, 1024
.equ UART_TX, 0xFF000000
.equ HALT, 0xFF000001

	ldi32 q0, CHAIN
	ldi32 q1, UART_TX
	ldi r8, -PASSES
	ldi r9, -PASSES >> 8
	ldi r10, 1
	ldi r11, 0
	st r10, (q1)		; the host starts
1:	ldq q0, q0, 0
	ldq q0, q0, 0
	add r8, r10
	adc r9, r11
	brcc 1b

	ldi32 q1, RESULTS
	stq q0, q1, 0
	ldi32 q1, HALT
	st r10, (q1)
