/*
SPI and SQI access routines for the SRAM and the EEPROM on the shared
memory bus.

Each memory samples on the rising edge of the clock and drives read data
after the falling edge (23LC1024 DS20005142E, page 12, 3.5 "Serial
Clock (SCK)"; 25LC1024 DS22064B, page 19, 3.5 "Serial Clock (SCK)"). An
`out` that lowers the clock also sets the data, and a separate `sbi`
raises the clock.

The SRAM routines leave the SRAM selected with the clock low, so that the
interpreter can continue the read. The next SRAM access selects it again,
and sram_deselect ends the access: then SRAM CS is high and DDRD is
BUS_DDR, as the EEPROM needs it. An SRAM access drives EEPROM CS low. SRAM
CS is EEPROM HOLD: an SRAM access pauses the EEPROM, and the EEPROM
continues after it (DS22064B, page 19, 3.6 "Hold (HOLD)"). Without an open
instruction, the EEPROM is then selected without a clock, which has no
effect. HOLD changes only while the clock is low, and SO is an input before
HOLD goes high.

Read routines sample a pin one or two cycles after the falling edge. The
latency of the pin synchronizer is not in 0838H (page 31, "Port B
Schematics"), so that one cycle is enough is unverified.

Copyright Marc Ketel
SPDX-License-Identifier: Apache-2.0
*/

// Sends one SPI byte to the selected EEPROM, MSB first, and reads one
// byte from SO. eeprom_send in stream.inc falls through to this first
// routine. The EEPROM drives SO after the falling edge, so a read
// samples each bit before the rising edge (SPI mode 0,0, DS22064B, page
// 5, Figure 1-3 "Serial Output Timing").
// Parameters: temp1 the byte.
// Returns: temp1 the byte read.
// Changes: temp2, bit_count.
eeprom_spi:
    ldi bit_count, 8
1:  ldi temp2, _BV(SRAM_CS)
    sbrc temp1, 7
    ldi temp2, _BV(SRAM_CS) | _BV(SI)
    out PORTD, temp2 // falling edge, EEPROM CS low
    lsl temp1
    sbic PIND, SO
    ori temp1, 1
    sbi PORTD, CLK // rising edge
    dec bit_count
    brne 1b
    cbi PORTD, CLK
    ret

// Selects the SRAM and sends the SQI instruction 02h + C and the address
// (DS20005142E, page 16, Figure 4-5 "Byte Read Mode SQI"; page 17, Figure
// 4-6 "Byte Write Mode SQI"). The SRAM ignores address bits 23-17 (page 5,
// 2.3 "Read Sequence").
// Parameters: C 0 for WRITE, 1 for READ, addr0 - addr2 the address.
// Changes: temp2, addr0, addr1.
sram_start:
    sbi PORTD, SRAM_CS
    ldi temp2, BUS_DDR_WRITE
    out PORTD, zero
    out DDRD, temp2
    sbi PORTD, CLK // nibble 0
    ldi temp2, 0x02
    adc temp2, zero
    out PORTD, temp2
    sbi PORTD, CLK
    out PORTD, temp2 // address bits 23-20
    sbi PORTD, CLK
    mov temp2, addr2
    andi temp2, 0x01
    out PORTD, temp2
    sbi PORTD, CLK
    SQI_BYTE addr1
    SQI_BYTE addr0
    ret

// Writes one byte to the SRAM: SQI WRITE 02h.
// Parameters: temp1 the byte, addr0 - addr2 the address.
// Changes: temp1, temp2, addr0, addr1.
sram_write:
    clc
    rcall sram_start
    SQI_BYTE temp1
    SRAM_WRITE_END
    ret

// Opens an SRAM read stream: SQI READ 03h with one dummy byte. The first
// nibble is then on the bus, and each falling edge gives the next one. In
// Sequential mode the read crosses page boundaries (DS20005142E, page 5,
// 2.2 "Modes of Operation").
// Parameters: addr0 - addr2 the address.
// Changes: temp2, addr0, addr1.
sram_open:
    sec
    rcall sram_start
    ldi temp2, BUS_DDR_READ
    out DDRD, temp2
    out PORTD, zero // dummy byte, 2 clocks
    sbi PORTD, CLK
    out PORTD, zero
    sbi PORTD, CLK
    out PORTD, zero
    ret

// Reads one SRAM byte.
// Parameters: addr0 - addr2 the address.
// Returns: temp1 the byte.
// Changes: temp2, addr0, addr1.
sram_read:
    rcall sram_open
    nop
    in temp1, PIND
    sbi PORTD, CLK
    out PORTD, zero
    swap temp1
    in temp2, PIND
    or temp1, temp2
    ret

// Ends an SRAM access. It has no effect without one.
// Changes: temp2.
sram_deselect:
    cbi DDRD, SO
    sbi PORTD, SRAM_CS
    ldi temp2, BUS_DDR
    out DDRD, temp2
    ret

// Deselects the EEPROM, which starts the write cycle after WRITE, and
// polls WIP with RDSR 05h until the write cycle ends (DS22064B, page 8,
// 2.2 "Write Sequence"; page 11, 2.4 "Read Status Register Instruction
// (RDSR)").
// Changes: temp1, temp2, bit_count.
eeprom_wait:
    sbi PORTD, EEPROM_CS
    cbi PORTD, EEPROM_CS
    ldi temp1, 0x05
    rcall eeprom_spi
    rcall eeprom_spi
    sbrc temp1, 0
    rjmp eeprom_wait
    sbi PORTD, EEPROM_CS
    ret
