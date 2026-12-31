/**
 * @file loader.c
 * @brief Loader with Intel HEX upload and `g`.
 *
 * Each record gets one character as reply: `.` when it is done, `!` when it
 * is wrong or its address is not writable. Data goes to the SRAM below
 * LOADER_RAM and to the program slot. Record types 00, 01 and 04 have a
 * function; other types only get a reply.
 *
 * The loader runs from SRAM at LOADER_RAM, because it writes the EEPROM.
 * The state is in locals of main.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#include "command.h"
#include "layout.h"
#include "miercomputer.h"

#define BYTE(address) (*(volatile unsigned char *)(address))
/* count, address, type, 255 data bytes, checksum */
#define RECORD_SIZE 260
/* 25LC1024 instructions (DS22064B, page 6, Table 2-1 "Instruction Set") */
#define WREN  0x06
#define WRITE 0x02
#define RDSR  0x05

/* Ends the WRITE and waits until WIP is 0. */
static void eeprom_wait(void)
{
    EEPROM_CS = 1;
    EEPROM_DATA = RDSR;
    while (EEPROM_DATA & 1) {
    }
}

/*
 * Writes a data record. The SRAM of the loader, the boot stage and the
 * loader in the EEPROM are not writable. Returns 0 for such a record. In
 * the EEPROM, it writes each page part with WREN and one WRITE. The EEPROM
 * ignores address bits 23-17.
 */
static int write_data(unsigned address, const unsigned char *data, int count)
{
    unsigned end = address + (unsigned)count;

    if ((address < SLOT && end > LOADER_RAM) || end > EEPROM_END) {
        return 0;
    }
    if (address < BOOT_EEPROM) {
        while (count-- > 0) {
            BYTE(address++) = *data++;
        }
        return 1;
    }
    while (address < end) {
        EEPROM_CS = 1;
        EEPROM_DATA = WREN;
        EEPROM_CS = 1;
        EEPROM_DATA = WRITE;
        EEPROM_DATA = (unsigned char)(address >> 16);
        EEPROM_DATA = (unsigned char)(address >> 8);
        EEPROM_DATA = (unsigned char)address;
        do {
            EEPROM_DATA = *data++;
            address++;
        } while (address < end && (address & 0xFF));
        eeprom_wait();
    }
    return 1;
}

/*
 * Receives an Intel HEX record after the ':' and replies '.', or '!' for a
 * wrong record. *base holds the extended linear address.
 */
static void hex_record(unsigned *base)
{
    unsigned char r[RECORD_SIZE];
    unsigned char sum = 0;
    int digits = 0;
    int bad = 0;
    int c;

    while ((c = getchar()) != '\r' && c != '\n') {
        int d = hex_digit(c);
        if (d < 0 || digits == 2 * RECORD_SIZE) {
            bad = 1;
        } else if (digits & 1) {
            r[digits++ >> 1] |= (unsigned char)d;
        } else {
            r[digits++ >> 1] = (unsigned char)(d << 4);
        }
    }
    int n = digits >> 1;
    for (int i = 0; i < n; i++) {
        sum += r[i];
    }
    if (bad || (digits & 1) || n < 5 || n != r[0] + 5 || sum) {
        putchar('!');
        return;
    }
    unsigned address = (*base + ((unsigned)r[1] << 8 | r[2])) & 0x00FFFFFF;
    if (r[3] == 0x04 && r[0] == 2) {
        *base = (unsigned)r[4] << 24 | (unsigned)r[5] << 16;
    } else if (r[3] == 0x00 && !write_data(address, r + 4, r[0])) {
        putchar('!');
        return;
    }
    putchar('.');
}

int main(void)
{
    char line[LINE_SIZE];
    unsigned base = 0;

    put_str("MierComputer loader\r\n");
    for (;;) {
        int c = getchar();
        if (c == ':') {
            hex_record(&base);
        } else if (c != '\r' && c != '\n') {
            const char *p = line + 1;
            unsigned a;
            read_line(line, c);
            if (line[0] == 'g' && parse(&p, &a)) {
                ((void (*)(void))a)();
            } else {
                put_str("?\r\n");
            }
        }
    }
}
