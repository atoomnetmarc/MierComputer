; MierComputer program that writes and reads the EEPROM through EEPROM_CS
; and EEPROM_DATA (docs/isa.md A.2), with the SPI instructions of the
; 25LC1024 (DS22064B, page 6, Table 2-1 "Instruction Set"). The raw
; access runs from SRAM. The program then continues in the EEPROM, reads
; the bytes back and stores the results in the SRAM from 0x100. The
; expected values are in tests/test_firmware.c.
;
; Registers in SRAM: q0 EEPROM_CS, q1 EEPROM_DATA, r8 = 1, r9 = 0, r10
; data, r11 - r12 the WIP polls, r15 = FFh.
;
; Copyright Marc Ketel
; SPDX-License-Identifier: Apache-2.0

	.include "miercomputer.inc"

.equ EEPROM, 0x00800000
.equ SRAM_CODE, 0x00000200
.equ RESULTS, 0x00000100
.equ PAGE, 0x010100
.equ IO_HALT, 0xFF000001
.equ IO_EEPROM_CS, 0xFF000008
.equ IO_EEPROM_DATA, 0xFF000009

.macro send byte
	ldi r10, \byte
	st r10, (q1)
.endm
.macro write_enable
	st r8, (q0)
	send 0x06
	st r9, (q0)
.endm

start:
	ldi r8, 1
	ldi r9, 0
	ldi r15, 0xFF

	; Copy sram_code to SRAM.
	ldi32 q0, EEPROM + sram_code - start
	ldi32 q1, SRAM_CODE
	ldi r10, end - sram_code - 1
copy:
	ld r11, (q0)
	st r11, (q1)
	add r0, r8
	adc r1, r9
	add r4, r8
	add r10, r15		; C = 0 after r10 = 0
	brcs copy

	ldi32 q0, SRAM_CODE
	jalr q0, q0

	; Back in the EEPROM: the poll count, the 3 written bytes and the
	; byte after them.
back:
	ldi32 q0, RESULTS
	ldi32 q1, EEPROM + PAGE
	st r11, (q0)
	add r0, r8
	st r12, (q0)
	add r0, r8
	ldi r13, 3
1:	ld r10, (q1)
	st r10, (q0)
	add r0, r8
	add r4, r8
	add r13, r15
	brcs 1b

	ldi32 q0, SRAM_CODE + write_enable_halt - sram_code
	jalr q0, q0

	; Runs from SRAM: WRITE of 3 bytes, then RDSR until WIP is 0, and
	; back to the EEPROM.
sram_code:
	ldi32 q0, IO_EEPROM_CS
	ldi32 q1, IO_EEPROM_DATA
	write_enable
	st r8, (q0)
	send 0x02
	send PAGE >> 16
	send (PAGE >> 8) & 0xFF
	send PAGE & 0xFF
	send 0x12
	send 0x34
	send 0x56
	st r9, (q0)		; starts the write cycle

	ldi r11, 0
	ldi r12, 0
	st r8, (q0)
	send 0x05
1:	add r11, r8
	adc r12, r9
	ld r10, (q1)
	ror r10			; C = WIP
	brcs 1b
	st r9, (q0)

	ldi32 q0, EEPROM + back - start
	jalr q0, q0

	; HALT deselects the EEPROM, so WREN completes.
write_enable_halt:
	ldi32 q0, IO_EEPROM_CS
	ldi32 q1, IO_EEPROM_DATA
	write_enable
	ldi32 q0, IO_HALT
	st r8, (q0)
end:

	.if end - sram_code > 256
	.error "sram_code exceeds the copy loop"
	.endif
