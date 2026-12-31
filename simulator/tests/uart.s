; MierComputer program that tests the UART. tests/test_firmware.c is the
; host: it answers each sync byte the program sends.
;
; 1. Sends 'S'. The host sends 257 bytes. The program waits for the
;    overrun without a read, so the ring buffer fills and the last byte
;    is lost.
; 2. Reads the 256 bytes and stores them and UART_STATUS in the SRAM
;    from 0x1000.
; 3. Sends 'D' and 16 bytes. The host answers 'D' with 4 bytes, which
;    arrive while the program sends (full duplex). Stores the 4 bytes.
; 4. Sends 'E' and reads UART_RX with an empty buffer. The host answers
;    'E' with 5Ah. Stores the byte.
;
; Registers: q0 result pointer, q1 I/O address, r8 = 1, r9 counter, r10
; byte, r11 = 0, r12 = FFh.
;
; Copyright Marc Ketel
; SPDX-License-Identifier: Apache-2.0

	.include "miercomputer.inc"

.equ IO, 0xFF000000
.equ UART_TX, 0
.equ HALT, 1
.equ UART_RX, 2
.equ UART_STATUS, 3
.equ RESULTS, 0x1000

.macro put rs
	st \rs, (q0)
	add r0, r8
	adc r1, r11
.endm

	ldi32 q0, RESULTS
	ldi32 q1, IO
	ldi r8, 1
	ldi r11, 0
	ldi r12, 0xFF

	ldi r10, 'S'
	st r10, (q1)
	ldi r4, UART_STATUS
1:	ld r10, (q1)
	ror r10
	ror r10			; C = overrun
	brcc 1b
	ld r10, (q1)
	put r10			; 0: status 3
	ldi r4, UART_RX
	ld r10, (q1)
	put r10			; 1: byte 0
	ldi r4, UART_STATUS
	ld r10, (q1)
	put r10			; 2: status 1, overrun cleared
	ldi r4, UART_RX
	ldi r9, 254
2:	ld r10, (q1)
	put r10			; 3 - 257: bytes 1 - 255
	add r9, r12
	brcs 2b
	ldi r4, UART_STATUS
	ld r10, (q1)
	put r10			; 258: status 0

	ldi r4, UART_TX
	ldi r10, 'D'
	st r10, (q1)
	ldi r10, 0xF8
	ldi r9, 15
3:	st r10, (q1)		; F8h - 07h
	add r10, r8
	add r9, r12
	brcs 3b
	ldi r4, UART_RX
	ldi r9, 3
4:	ld r10, (q1)
	put r10			; 259 - 262: the 4 bytes
	add r9, r12
	brcs 4b

	ldi r4, UART_TX
	ldi r10, 'E'
	st r10, (q1)
	ldi r4, UART_RX
	ld r10, (q1)
	put r10			; 263: 5Ah

	ldi r4, HALT
	st r10, (q1)
