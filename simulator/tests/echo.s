; MierComputer program that reads UART_RX and writes each byte to
; UART_TX. After the byte 00h it executes HALT.
;
; Registers: q0 UART_TX address, q1 UART_RX address, r9 zero test, r10
; byte.
;
; Copyright Marc Ketel
; SPDX-License-Identifier: Apache-2.0

	.include "miercomputer.inc"

.equ IO, 0xFF000000
.equ UART_TX, 0
.equ HALT, 1
.equ UART_RX, 2

	ldi32 q0, IO + UART_TX
	ldi32 q1, IO + UART_RX
1:	ld r10, (q1)
	st r10, (q0)
	mov r9, r10
	neg r9			; C = (r10 != 0)
	brcs 1b
	ldi r0, HALT
	st r10, (q0)
