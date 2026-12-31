/*
The EEPROM read stream of the interpreter. eeprom_send falls through to
eeprom_spi, so memory.inc follows this file.

Copyright Marc Ketel
SPDX-License-Identifier: Apache-2.0
*/

// Opens the EEPROM read stream: READ 03h and the address (DS22064B, page
// 7, "Read Sequence"). The EEPROM ignores address bits 23-17, so a
// MierComputer address in 0x00800000 - 0x0081FFFF selects the EEPROM
// byte. A start bit on RX ends the stream, see eeprom_abort.
// Parameters: addr0 - addr2 the address.
// Changes: temp1, temp2, bit_count. Ends an SRAM access.
eeprom_open:
    rcall sram_deselect
    sbi PORTD, EEPROM_CS
    cbi PORTD, EEPROM_CS
    ldi temp1, 0x03
    rcall eeprom_send
    mov temp1, addr2
    rcall eeprom_send
    mov temp1, addr1
    rcall eeprom_send
    mov temp1, addr0
    rjmp eeprom_send

// A start bit on RX during an EEPROM read: receives the frame. The UART
// tick loop then continues at `jump`, which opens the stream again at pc.
eeprom_abort:
    rjmp uart_rx_start

// Tests RX for a start bit, then sends and reads one byte as eeprom_spi. A
// read ignores the byte that it sends: the EEPROM ignores SI after the
// address (DS22064B, page 7, "Read Sequence").
// Parameters: temp1 the byte.
// Returns: temp1 the byte read.
// Changes: temp2, bit_count.
eeprom_next:
eeprom_send:
    sbis PINB, RX
    rjmp eeprom_abort
