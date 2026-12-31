/*
Definitions and macros of the AT90S1200 platform: AT90S1200 (0838H),
23LC1024 SRAM (DS20005142E) and 25LC1024 EEPROM (DS22064B), all at 5 V. The
AT90S1200 runs at 12 MHz, which requires VCC 4.0 - 6.0 V (0838H, page 50,
Table 23 "External Clock Drive").

Pin         Function
PD0 - PD3   SIO0 - SIO3 of the SRAM; EEPROM SI on SIO0, SO on SIO1
PD4         SCK of both memories
PD5         SRAM CS and EEPROM HOLD, pull-up
PD6         EEPROM CS, pull-up
PB0 - PB4   GPIO0 - GPIO4
PB5         UART RX, pull-up; ISP MOSI
PB6         LED to 5 V, open-drain; ISP MISO
PB7         UART TX, open-drain with pull-up; ISP SCK

The AVR pins are tri-stated until the end of reset (0838H, page 30, "Port B
as General Digital I/O"; page 34), so external pull-ups keep the memories
idle:
- SRAM CS and EEPROM CS: both memories need a high-to-low transition on CS
  before the first instruction (DS20005142E, page 11, 2.7 "Power-On State";
  DS22064B, page 13, 2.7 "Power-On State").
- SRAM SIO3: in SPI mode it is HOLD, which "must be held high any time this
  function is not being used" (DS20005142E, page 13, 3.6 "Hold Function").
- SRAM SIO2: it "should not be left floating" (DS20005142E, page 12, 3.3
  "Serial I/O 2 (SIO2)").
A series resistor on RX limits the current when an ISP programmer drives
MOSI against the UART transmitter. EEPROM WP connects to VCC.

Copyright Marc Ketel
SPDX-License-Identifier: Apache-2.0
*/

// I/O registers and bits by name, with I/O addresses for in and out.
#define __SFR_OFFSET 0
#include <avr/io.h>

// Memory bus on port D. Both CS are active low.
#define DATA 0x0F
#define SI 0
#define SO 1
#define CLK 4
#define SRAM_CS 5
#define EEPROM_CS 6

// While SRAM CS is high, SO is an input and the other bus pins are outputs:
// the EEPROM drives SO while its read stream is open.
#define BUS_DDR (_BV(EEPROM_CS) | _BV(SRAM_CS) | _BV(CLK) | (DATA & ~_BV(SO)))
// The AVR drives the data to the SRAM, or the SRAM drives it.
#define BUS_DDR_WRITE (BUS_DDR | DATA)
#define BUS_DDR_READ (BUS_DDR & ~DATA)

// Port B. PORTB bits 5 - 7 are always 0: DDRB bit 6 = 1 switches the LED on,
// and DDRB bit 7 = 1 drives TX low.
#define GPIO_MASK 0x1F
#define RX PB5
#define LED PB6
#define TX PB7

// Registers of the memory routines.
#define byte0 r16 // first byte of an instruction, or free
#define byte1 r17 // second byte of an instruction, or free
#define temp1 r19 // data byte, temporary
#define temp2 r20 // temporary
#define addr0 r26 // address bits 7-0
#define addr1 r27 // address bits 15-8
#define addr2 r28 // address bits 23-16
#define bit_count r31 // SPI bits left
#define zero r31 // the same register: 0 outside eeprom_spi. As PORTD, it selects both memories with the clock low

// Sends one SQI byte from \src, high nibble first. Changes \src and temp2.
.macro SQI_BYTE src
    mov temp2, \src
    swap temp2
    andi temp2, DATA
    out PORTD, temp2
    sbi PORTD, CLK
    andi \src, DATA
    out PORTD, \src
    sbi PORTD, CLK
.endm

// Ends a write: the clock goes low, and SO becomes an input before SRAM CS
// can go high.
.macro SRAM_WRITE_END
    out PORTD, zero
    cbi DDRD, SO
.endm
