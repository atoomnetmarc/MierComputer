/*
Power-up sequence, steps 2 - 4. In step 1, the AVR leaves reset, and in
step 5 the interpreter starts (core/fetch.S). The code runs from the reset
vector and ends with the SRAM in SQI mode and the EEPROM ready.

Copyright Marc Ketel
SPDX-License-Identifier: Apache-2.0
*/

    // Step 2: LED on, both memories deselected, clock low.
    sbi DDRB, LED
    clr zero
    ldi temp2, _BV(EEPROM_CS) | _BV(SRAM_CS)
    out PORTD, temp2
    ldi temp2, BUS_DDR_WRITE
    out DDRD, temp2

    // Step 3: SRAM RSTIO FFh in SQI form (23LC1024 DS20005142E, page 18,
    // Figure 4-8), 2 nibbles. It returns an SRAM that is still in SQI mode
    // after a warm reset to SPI mode. That an SRAM in SPI mode ignores these
    // 2 clocks is unverified.
    ldi temp2, _BV(EEPROM_CS) | DATA
    out PORTD, temp2
    sbi PORTD, CLK
    out PORTD, temp2
    sbi PORTD, CLK
    cbi PORTD, CLK
    sbi PORTD, SRAM_CS

    // Then EQIO 38h in SPI form (page 16, Figure 4-4): SIO0 carries the
    // bits, and SIO2 and SIO3 (HOLD) are high.
    ldi temp1, 0x38
    ldi byte0, 8
1:  ldi temp2, _BV(EEPROM_CS) | 0x0C
    sbrc temp1, 7
    ldi temp2, _BV(EEPROM_CS) | 0x0C | _BV(SI)
    out PORTD, temp2
    sbi PORTD, CLK
    lsl temp1
    dec byte0
    brne 1b
    cbi PORTD, CLK
    cbi DDRD, SO
    sbi PORTD, SRAM_CS

    // Step 4: poll WIP with RDSR 05h until a write cycle of the EEPROM
    // before a warm reset ends (25LC1024 DS22064B, page 11, 2.4 "Read
    // Status Register Instruction (RDSR)"; page 13, 2.6 "Data
    // Protection").
    rcall eeprom_wait
