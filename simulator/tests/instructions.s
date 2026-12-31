; MierComputer program that tests each instruction. Each `result` stores
; a register and C at the next 2 bytes of SRAM from 0x100. The expected
; values are in tests/test_firmware.c. `result` leaves C = 0.
;
; Registers: q3 result pointer, r8 = 1, r9 C, r10 and r11 operands, q0
; and q1 addresses.
;
; Copyright Marc Ketel
; SPDX-License-Identifier: Apache-2.0

	.include "miercomputer.inc"

.equ EEPROM, 0x00800000
.equ SRAM_CODE, 0x00000200
.equ IO_HALT, 0xFF000001
.equ IO_LED, 0xFF000004
.equ IO_GPIO, 0xFF000010
.equ IO_GPIO_DIR, 0xFF000011

.macro result rs
	ldi r9, 0
	adc r9, r9		; r9 = C
	st \rs, (q3)
	add r12, r8
	st r9, (q3)
	add r12, r8
.endm
.macro setc
	ldi r9, 0xFF
	add r9, r9
.endm
.macro clrc
	ldi r9, 0
	add r9, r9
.endm

start:
	ldi32 q3, 0x100
	ldi r8, 1

	setc
	ldi r10, 0x5A
	result r10		; 0: 5A, C 1
	clrc
	mov r11, r10
	result r11		; 1: 5A, C 0

	ldi r10, 0xF0
	ldi r11, 0x20
	add r10, r11
	result r10		; 2: 10, C 1
	setc
	adc r10, r11
	result r10		; 3: 31, C 0

	ldi r10, 0x30
	ldi r11, 0x0F
	clrc
	or r10, r11
	result r10		; 4: 3F, C 0
	setc
	xor r10, r11
	result r10		; 5: 30, C 1

	ldi r10, 0x81
	clrc
	ror r10
	result r10		; 6: 40, C 1
	ldi r10, 0x02
	setc
	ror r10
	result r10		; 7: 81, C 0
	ldi r10, 0x0F
	clrc
	com r10
	result r10		; 8: F0, C 1
	ldi r10, 0x01
	neg r10
	result r10		; 9: FF, C 1
	ldi r10, 0
	neg r10
	result r10		; 10: 00, C 0

	setc
	ldi r10, 1
	brcc 1f
	ldi r10, 2
1:	result r10		; 11: 02, C 1
	clrc
	ldi r10, 3
	brcc 1f
	ldi r10, 4
1:	result r10		; 12: 03, C 0
	setc
	ldi r10, 5
	brcs 1f
	ldi r10, 6
1:	result r10		; 13: 05, C 1
	clrc
	ldi r10, 7
	brcs 1f
	ldi r10, 8
1:	result r10		; 14: 08, C 0
	ldi r10, 9
	br 1f
	ldi r10, 10
1:	result r10		; 15: 09, C 0

	; SRAM: store and load at 0x01ABCD.
	ldi32 q0, 0x0001ABCD
	ldi r10, 0xA7
	st r10, (q0)
	ldi r10, 0
	ld r10, (q0)
	result r10		; 16: A7, C 0

	; EEPROM: load, and a store without effect, also not on the SRAM
	; address without bit 23.
	ldi32 q0, EEPROM + data - start
	ldi32 q1, data - start
	ldi r10, 0x55
	st r10, (q1)
	ld r10, (q0)
	result r10		; 17: C3, C 0
	st r8, (q0)
	ld r10, (q0)
	result r10		; 18: C3, C 0
	ld r10, (q1)
	result r10		; 19: 55, C 0

	; Copy sram_code to SRAM with a backward branch: each ld from the
	; EEPROM opens the read stream again.
	ldi32 q0, EEPROM + sram_code - start
	ldi32 q1, SRAM_CODE
	ldi r10, data - sram_code - 1
	ldi r9, 0xFF
copy:
	ld r11, (q0)
	st r11, (q1)
	add r0, r8
	add r4, r8
	add r10, r9		; C = 0 after r10 = 0
	brcs copy

	; Call sram_code in SRAM. Target bits 31-24 and bit 0 are ignored.
	ldi32 q0, 0x12000000 + SRAM_CODE + 1
	ldi r11, 0
	jalr q1, q0
	result r11		; 20: 77, C 0 (from the copy loop)
	result r4		; 21: 0A, C 0 (link in SRAM: 0x0000020A)
	result r5		; 22: 02, C 0
	result r6		; 23: 00, C 0
	result r7		; 24: 00, C 0

	; GPIO: PB0, PB2 and PB4 outputs. PORTB bits 1 and 3 are the
	; internal pull-ups of the inputs.
	ldi32 q0, IO_GPIO_DIR
	ldi r10, 0x15
	st r10, (q0)
	ldi32 q0, IO_GPIO
	ldi r10, 0xFF
	st r10, (q0)
	ld r10, (q0)
	result r10		; 25: 1F, C 0
	ldi r10, 0x0A
	st r10, (q0)
	ld r10, (q0)
	result r10		; 26: 0A, C 0

	; lea keeps C: a carry into byte 1, and -1 with a borrow into
	; byte 2 with qd = qs.
	ldi32 q0, 0x0001ABFF
	setc
	lea q1, q0, 1
	result r4		; 27: 00, C 1
	result r5		; 28: AC, C 0
	ldi32 q0, 0x00010000
	lea q0, q0, -1
	result r1		; 29: FF, C 0
	result r2		; 30: 00, C 0

	; ldq and stq keep C: stq at a negative offset, ldq at a positive
	; offset over a 32-byte page, ldq with qd = qs, and stq with qd = qs.
	ldi32 q0, 0x00000322
	ldi32 q1, 0xD4C3B2A1
	setc
	stq q1, q0, -4
	result r0		; 31: 22, C 1
	ldi32 q0, 0x00000300
	ldi32 q1, 0
	ldq q1, q0, 0x1E
	result r4		; 32: A1, C 0
	result r5		; 33: B2, C 0
	result r6		; 34: C3, C 0
	result r7		; 35: D4, C 0
	setc
	ldq q0, q0, 0x1E
	result r0		; 36: A1, C 1
	result r3		; 37: D4, C 0
	ldi32 q0, 0x00000340
	stq q0, q0, 1
	ldq q1, q0, 1
	result r4		; 38: 40, C 0
	result r5		; 39: 03, C 0

	; ldq from the EEPROM keeps C. stq to it has no effect, also not on
	; the SRAM address without bit 23, and keeps C.
	ldi32 q0, EEPROM + data - start - 1
	setc
	ldq q1, q0, 1
	result r4		; 40: C3, C 1
	result r5		; 41: 96, C 0
	result r6		; 42: 3C, C 0
	result r7		; 43: 69, C 0
	ldi32 q1, 0x00000340
	stq q1, q1, 0
	ldi32 q0, EEPROM + 0x340
	setc
	stq q0, q0, 0
	result r0		; 44: 40, C 1
	ldq q1, q1, 0
	result r6		; 45: 00, C 0

	ldi32 q0, IO_LED
	ldi r10, 0
	st r10, (q0)
	ldi r10, 1
	st r10, (q0)
	ldi32 q0, IO_HALT
	st r10, (q0)

	; Runs from SRAM and returns to the link in q1: ld from SRAM, st of
	; the same byte back to SRAM, and ld from the EEPROM at the link.
sram_code:
	ld r10, (q0)
	st r10, (q0)
	ld r10, (q1)
	ldi r11, 0x77
	jalr q1, q1

data:
	.byte 0xC3, 0x96, 0x3C, 0x69
