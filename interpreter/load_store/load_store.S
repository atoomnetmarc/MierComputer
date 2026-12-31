/*
ld and st: SRAM, EEPROM and the I/O registers (docs/isa.md, A.1 and
A.2). Z holds rd or rs. IO_SPACE selects I/O, then EEPROM_SPACE the
EEPROM.

address      name          bit 4 3 2 0   ld              st
0xFF000000   UART_TX           0 0 0 0                   st_uart_tx
0xFF000001   HALT              0 0 0 1                   st_halt
0xFF000002   UART_RX           0 0 0 0   ld_uart_rx
0xFF000003   UART_STATUS       0 0 0 1   ld_io
0xFF000004   LED               0 0 1 0                   st_led
0xFF000008   EEPROM_CS         0 1 0 0                   st_eeprom_cs
0xFF000009   EEPROM_DATA       0 1 0 1   ld_eeprom_data  st_eeprom
0xFF000010   GPIO              1 0 0 0   ld_gpio         st_gpio
0xFF000011   GPIO_DIR          1 0 0 1                   st_gpio_dir

ld decodes bits 4, 3 and 0, st decodes bits 4, 2, 3 and 0.

Copyright Marc Ketel
SPDX-License-Identifier: Apache-2.0
*/

// I/O address bits in addr0.
#define IO_GPIO 4 // GPIO, GPIO_DIR
#define IO_EEPROM 3 // EEPROM_CS, EEPROM_DATA
#define IO_LED 2 // LED
#define IO_ODD 0 // HALT, UART_STATUS, EEPROM_DATA, GPIO_DIR

load_store:
    SELECT_RS
    rcall load_quad
    SELECT_RD
    sbrc byte0, OPCODE0
    rjmp op_st
    sbrc addr3, IO_SPACE
    rjmp ld_io
    sbrc addr2, EEPROM_SPACE
    rjmp ld_eeprom
    rcall sram_read
    st Z, temp1
    rjmp resume

    // ld and ldq from the EEPROM. pc goes back to the instruction during the
    // read, so that `jump` runs it again after a start bit ends the read
    // (eeprom_abort).
ld_eeprom:
    subi pc0, 2
    sbci pc1, 0
    sbci pc2, 0
    rcall eeprom_open
    rcall eeprom_next
    sbrc byte0, OPCODE3
    rjmp ldq_eeprom
ld_eeprom_last:
    st Z, temp1
    subi pc0, lo8(-2)
    sbci pc1, hi8(-2)
    sbci pc2, hlo8(-2)
    rjmp jump

    // The other 3 bytes of ldq. qd can be qs, so it changes after the last
    // byte, when no start bit can end the read.
ldq_eeprom:
    mov addr0, temp1
    rcall eeprom_next
    mov addr1, temp1
    rcall eeprom_next
    mov addr2, temp1
    rcall eeprom_next
    st Z, addr0
    inc ZL
    st Z, addr1
    inc ZL
    st Z, addr2
    inc ZL
    rjmp ld_eeprom_last

ld_io:
    sbrc addr0, IO_GPIO
    rjmp ld_gpio
    sbrc addr0, IO_EEPROM
    rjmp ld_eeprom_data
    sbrs addr0, IO_ODD
    rjmp ld_uart_rx
    st Z, uart_status // UART_STATUS
    rjmp fetch
ld_gpio:
    in temp1, PINB
    andi temp1, GPIO_MASK
    st Z, temp1
    rjmp fetch

    // EEPROM_DATA: reads one byte from SO.
ld_eeprom_data:
    rcall sram_deselect
    rcall eeprom_spi
    st Z, temp1
    rjmp resume

op_st:
    ld temp1, Z
    sbrc addr3, IO_SPACE
    rjmp st_io
    sbrs addr2, EEPROM_SPACE // a store to the EEPROM has no effect
    rcall sram_write
    rjmp resume
st_io:
    sbrc addr0, IO_GPIO
    rjmp st_gpio
    sbrc addr0, IO_LED
    rjmp st_led
    sbrc addr0, IO_EEPROM
    rjmp st_eeprom
    sbrs addr0, IO_ODD
    rjmp st_uart_tx

st_halt:
    // HALT: LED off, then stop. sleep without SE in MCUCR does nothing
    // (0838H, page 18, "Bit 5 - SE: Sleep Enable"). simavr ends the
    // simulation on sleep with interrupts off. The EEPROM is deselected,
    // which completes a raw EEPROM instruction.
    sbi PORTD, EEPROM_CS
    cbi DDRB, LED
halt:
    sleep
    rjmp halt

st_led:
    sbrc temp1, 0
    sbi DDRB, LED
    sbrs temp1, 0
    cbi DDRB, LED
    rjmp fetch

// GPIO sets PORTB bits 0 - 4, GPIO_DIR sets DDRB bits 0 - 4. PORTB bits
// 5 - 7 are always 0 (platform/defs.inc), and DDRB keeps the
// LED and TX bits.
st_gpio:
    andi temp1, GPIO_MASK
    sbrc addr0, IO_ODD
    rjmp st_gpio_dir
    out PORTB, temp1
    rjmp fetch
st_gpio_dir:
    in temp2, DDRB
    andi temp2, ~GPIO_MASK & 0xFF
    or temp1, temp2
    out DDRB, temp1
    rjmp fetch

// Raw EEPROM access. EEPROM_CS deselects the EEPROM and selects it again,
// for each value: a selected EEPROM without a clock does nothing.
// EEPROM_DATA sends one SPI byte.
st_eeprom:
    rcall sram_deselect
    sbrs addr0, IO_ODD
    rjmp st_eeprom_cs
    rcall eeprom_spi
    rjmp resume
st_eeprom_cs:
    sbi PORTD, EEPROM_CS
    cbi PORTD, EEPROM_CS
    rjmp jump
