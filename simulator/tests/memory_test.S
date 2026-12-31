/*
Test firmware for the power-up sequence and the memory routines. The
registers r0 - r6 hold the results for tests/test_firmware.c.

Copyright Marc Ketel
SPDX-License-Identifier: Apache-2.0
*/

#include "platform/defs.inc"
#include "memory/power_up.inc"

    // EEPROM stream at the reset vector: bytes 0 and 1.
    clr addr0
    clr addr1
    ldi addr2, 0x80
    rcall eeprom_open
    rcall eeprom_next
    mov r0, temp1
    rcall eeprom_next
    mov r1, temp1

    // SRAM: write A5h to 012345h and read it back, then read 004321h.
    ldi addr0, 0x45
    ldi addr1, 0x23
    ldi addr2, 0x01
    ldi temp1, 0xA5
    rcall sram_write
    ldi addr0, 0x45
    ldi addr1, 0x23
    rcall sram_read
    mov r2, temp1
    ldi addr0, 0x21
    ldi addr1, 0x43
    ldi addr2, 0x00
    rcall sram_read
    mov r3, temp1
    rcall sram_deselect

    // The EEPROM stream continues after the SRAM accesses: byte 2.
    rcall eeprom_next
    mov r4, temp1

    // Restart the stream at 0x00812345: bytes 012345h and 012346h.
    ldi addr0, 0x45
    ldi addr1, 0x23
    ldi addr2, 0x81
    rcall eeprom_open
    rcall eeprom_next
    mov r5, temp1
    rcall eeprom_next
    mov r6, temp1

    // simavr ends the simulation on sleep with interrupts off.
done:
    sleep
    rjmp done

// eeprom_abort continues here; RX stays high in this test.
uart_rx_start:
    rjmp uart_rx_start

#include "memory/stream.inc"
#include "memory/memory.inc"
