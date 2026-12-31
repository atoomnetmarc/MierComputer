; MierComputer program that blinks the LED: 4 toggles with a delay before
; each toggle, then HALT after one more delay. The LED is on after reset
; and HALT switches it off (docs/isa.md, Appendix A.2).
;
; Registers: q0 I/O address, r8 = 1, r9 toggle counter, r10 LED value,
; r11 and r12 delay counters, r13 = FFh.
;
; Copyright Marc Ketel
; SPDX-License-Identifier: Apache-2.0

	.include "miercomputer.inc"

.equ IO, 0xFF000000
.equ HALT, 1
.equ LED, 4
.equ DELAY, 24			; delay of (DELAY + 1) * 256 loops: 0.5 s at the interpreter speed in simavr

	ldi32 q0, IO
	ldi r0, LED
	ldi r8, 1
	ldi r13, 0xFF
	ldi r9, 4
	ldi r10, 1
	ldi r11, 0xFF
1:	ldi r12, DELAY
2:	add r11, r13		; C = 0 after r11 = 0
	brcs 2b
	add r12, r13
	brcs 2b
	add r9, r13
	brcc 3f
	xor r10, r8
	st r10, (q0)
	br 1b
3:	ldi r0, HALT
	st r10, (q0)
