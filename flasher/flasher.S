/*
Flasher for the AT90S1200 platform: receives Intel HEX over the UART and
writes the data to the 25LC1024 EEPROM.

Records: 00 data, 01 end of file, 04 extended linear address; other
types only get a reply. The flasher checks the checksum of each record
and replies with one character: '.' for success, '!' for a checksum
error. A record is written only after its checksum is correct, so the
data waits in SRAM 0x000000 - 0x0000FF. The EEPROM ignores address bits
23-17 (25LC1024 DS22064B, page 7, "Read Sequence"), and bits 31-24
select nothing: 0x00800000 and 0x00000000 are the first EEPROM byte.

The data of a record goes to the EEPROM with Write Enable (06h) and one
WRITE (02h) per 256-byte page, so a record that crosses a page boundary
gets two WRITEs. After each WRITE the flasher polls WIP (DS22064B, page
8, 2.2 "Write Sequence"; page 10, 2.3 "Write Enable (WREN) and Write
Disable (WRDI)"; page 11, 2.4 "Read Status Register Instruction
(RDSR)"). The EEPROM needs no erase.

After the end of file record the flasher switches the LED off and
sleeps.

UART: 9600 baud 8N1 on the pins of platform/defs.inc, with cycle-counted
delay loops. The host waits for the reply before the next record,
because the flasher receives nothing while it writes the EEPROM.

The hardware stack holds 3 return addresses (0838H, page 8, "Subroutine
and Interrupt Hardware Stack"), so no call chain is deeper than 3.

Copyright Marc Ketel
SPDX-License-Identifier: Apache-2.0
*/

#include "platform/defs.inc"
#include "memory/power_up.inc"

// Registers.
#define nibble r16 // high nibble of a hex byte
#define bits r17 // UART bits left
#define uart_byte r18 // received or sent byte
#define dest0 r21 // EEPROM address bits 7-0
#define dest1 r22 // EEPROM address bits 15-8
#define dest2 r23 // EEPROM address bits 23-16
#define ext_addr r24 // address bits 23-16 from record 04
#define sum r25 // checksum
#define length r29 // byte count
#define rec_type r30 // record type
#define index r15 // data byte in the SRAM

// Delay loop counts at 12 MHz, 1250 cycles per bit. A loop with count N
// takes 4N + 3 cycles. RX: the first sample 1874 cycles after the start
// bit edge, then every 1248 cycles. TX: a bit of about 1250 cycles. IDLE:
// 11 bits of RX high, 6 cycles per count.
#define RX_FIRST 466
#define BIT 309
#define IDLE 2292

// Sets the memory address to data byte index. addr2 is always 0.
.macro INDEX_ADDR
    mov addr0, index
    clr addr1
.endm

    clr ext_addr

// Waits for the next record. tests/test_firmware.c finds the global
// symbol and sends the first record when the flasher gets there.
    .global record
record:
    rcall uart_rx
    cpi uart_byte, ':'
    brne record
    clr sum
    rcall hex_byte
    mov length, uart_byte
    rcall hex_byte
    mov dest1, uart_byte
    rcall hex_byte
    mov dest0, uart_byte
    rcall hex_byte
    mov rec_type, uart_byte

    // The data bytes to SRAM 0x000000, then the checksum byte.
    clr addr2
    clr index
data:
    cp index, length
    breq checksum
    rcall hex_byte
    mov temp1, uart_byte
    INDEX_ADDR
    rcall sram_write
    inc index
    rjmp data
checksum:
    rcall hex_byte
    ldi uart_byte, '!'
    tst sum
    brne reply

    clr index
    cpi rec_type, 0x04
    brne not_extended
    inc index
    INDEX_ADDR
    rcall sram_read
    mov ext_addr, temp1
    rjmp success
not_extended:
    cpi rec_type, 0x01
    breq end_of_file
    tst rec_type
    brne success

    // A WRITE starts at the first byte and at each page start. During
    // an SRAM access, SRAM CS holds the EEPROM (DS22064B, page 19, 3.6 "Hold
    // (HOLD)").
    mov dest2, ext_addr
    rcall sram_deselect
program:
    cp index, length
    breq written
    tst index
    breq write
    tst dest0
    brne next
    rcall eeprom_wait
write:
    cbi PORTD, EEPROM_CS
    ldi temp1, 0x06
    rcall eeprom_spi
    sbi PORTD, EEPROM_CS
    cbi PORTD, EEPROM_CS
    ldi temp1, 0x02
    rcall eeprom_spi
    mov temp1, dest2
    rcall eeprom_spi
    mov temp1, dest1
    rcall eeprom_spi
    mov temp1, dest0
    rcall eeprom_spi
next:
    INDEX_ADDR
    rcall sram_read
    rcall sram_deselect
    rcall eeprom_spi
    inc index
    subi dest0, 0xFF // address + 1
    sbci dest1, 0xFF
    sbci dest2, 0xFF
    rjmp program
written:
    rcall eeprom_wait

success:
    ldi uart_byte, '.'
reply:
    rcall uart_tx
    rjmp record

end_of_file:
    ldi uart_byte, '.'
    rcall uart_tx
    ldi temp1, lo8(BIT) // the stop bit
    ldi temp2, hi8(BIT)
2:  subi temp1, 1
    sbci temp2, 0
    brcc 2b
    cbi DDRB, LED
    // sleep without SE does nothing (0838H, page 18); simavr ends the
    // simulation on sleep with interrupts off.
1:  sleep
    rjmp 1b

// Receives two hex digits into uart_byte and adds the byte to sum. A digit is
// 0 - 9, A - F or a - f.
hex_byte:
    rcall hex_digit
    swap uart_byte
    mov nibble, uart_byte
    rcall hex_digit
    or uart_byte, nibble
    add sum, uart_byte
    ret
hex_digit:
    rcall uart_rx
    subi uart_byte, '0'
    cpi uart_byte, 10
    brlo 1f
    andi uart_byte, 0xDF // a - f to A - F
    subi uart_byte, 'A' - '0' - 10
1:  ret

// Receives one byte into uart_byte: waits for the start bit and samples each
// bit at its centre, up to the stop bit, so that the next falling edge is
// the next start bit. Changes bits, temp1 and temp2.
uart_rx:
    sbic PINB, RX
    rjmp uart_rx
    ldi temp1, lo8(RX_FIRST)
    ldi temp2, hi8(RX_FIRST)
    ldi bits, 9
2:  subi temp1, 1
    sbci temp2, 0
    brcc 2b
    clc
    sbic PINB, RX
    sec
    ror uart_byte
    ldi temp1, lo8(BIT)
    ldi temp2, hi8(BIT)
    dec bits
    brne 2b
    rol uart_byte // data bit 0 from C, the stop bit to C
    ret

// Waits until RX is high for 11 bits, so that the rest of the line, such as
// CR LF, has ended before the host gets the reply and sends the next
// record. Then sends uart_byte: the start bit, 8 data bits LSB first and the
// stop bit. It returns when it releases TX for the stop bit, so that it
// receives a record that the host sends right after the reply. TX is open
// drain: DDRB bit 7 = 1 drives TX low. Changes bits, uart_byte, temp1 and temp2.
uart_tx:
    ldi temp1, lo8(IDLE)
    ldi temp2, hi8(IDLE)
1:  sbis PINB, RX
    rjmp uart_tx
    subi temp1, 1
    sbci temp2, 0
    brcc 1b
    ldi bits, 10
    clc // start bit
5:  brcs 2f
    sbi DDRB, TX
    rjmp 3f
2:  cbi DDRB, TX
3:  dec bits
    brne 4f
    ret
4:  ldi temp1, lo8(BIT)
    ldi temp2, hi8(BIT)
6:  subi temp1, 1
    sbci temp2, 0
    brcc 6b
    sec // stop bit after the data bits
    ror uart_byte
    rjmp 5b

#include "memory/memory.inc"
