; MierComputer instructions as avr-as macros, encoded as in docs/isa.md
; section 2. A macro takes precedence over the AVR instruction with the
; same name. `avr-objcopy -O binary` turns the object into a flash image.
;
; Copyright Marc Ketel
; SPDX-License-Identifier: Apache-2.0

.equ r0, 0
.equ r1, 1
.equ r2, 2
.equ r3, 3
.equ r4, 4
.equ r5, 5
.equ r6, 6
.equ r7, 7
.equ r8, 8
.equ r9, 9
.equ r10, 10
.equ r11, 11
.equ r12, 12
.equ r13, 13
.equ r14, 14
.equ r15, 15
.equ q0, 0
.equ q1, 4
.equ q2, 8
.equ q3, 12

.macro ldi rd, imm8
	.byte 0x00 | (\rd), (\imm8) & 0xFF
.endm
.macro mov rd, rs
	.byte 0x10 | (\rd), \rs
.endm
.macro ld rd, qs
	.byte 0x20 | (\rd), \qs
.endm
.macro st rs, qs
	.byte 0x30 | (\rs), \qs
.endm
; ldq qd, qs, imm8 and stq qd, qs, imm8
.macro ldq qd, qs, imm8
	.byte 0xC0 | (\qd) | (\qs) >> 2, (\imm8) & 0xFF
.endm
.macro stq qd, qs, imm8
	.byte 0xD0 | (\qd) | (\qs) >> 2, (\imm8) & 0xFF
.endm
.macro add rd, rs
	.byte 0x40 | (\rd), \rs
.endm
.macro adc rd, rs
	.byte 0x50 | (\rd), \rs
.endm
.macro or rd, rs
	.byte 0x60 | (\rd), \rs
.endm
.macro xor rd, rs
	.byte 0x70 | (\rd), \rs
.endm
.macro ror rd
	.byte 0x80 | (\rd), 0x00
.endm
.macro com rd
	.byte 0x80 | (\rd), 0x01
.endm
.macro neg rd
	.byte 0x80 | (\rd), 0x02
.endm
; AVR instructions that MierComputer does not have.
.macro sub rd, rs
	.error "sub is not a MierComputer instruction"
.endm
.macro sbc rd, rs
	.error "sbc is not a MierComputer instruction"
.endm
.macro and rd, rs
	.error "and is not a MierComputer instruction"
.endm
.macro lsr rd
	.error "lsr is not a MierComputer instruction"
.endm
.macro asr rd
	.error "asr is not a MierComputer instruction"
.endm
.macro br_cond cond, target
.Lbr\@:
	.byte 0x90 | (\cond), ((\target - .Lbr\@) / 2) & 0xFF
.endm
.macro br target
	br_cond 0, \target
.endm
.macro brcs target
	br_cond 1, \target
.endm
.macro brcc target
	br_cond 2, \target
.endm
.macro jalr qd, qs
	.byte 0xA0 | (\qd), \qs
.endm
.macro lea qd, qs, imm8
	.byte 0xB0 | (\qd) | (\qs) >> 2, (\imm8) & 0xFF
.endm

; Loads a 32-bit value into a quad: 4 ldi.
.macro ldi32 qd, value
	ldi (\qd), (\value)
	ldi (\qd) + 1, (\value) >> 8
	ldi (\qd) + 2, (\value) >> 16
	ldi (\qd) + 3, (\value) >> 24
.endm
