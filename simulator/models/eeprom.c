/**
 * @file eeprom.c
 * @brief Functional model of the 25LC1024 128 KiB SPI EEPROM.
 *
 * The model implements the instructions of the MierComputer design and
 * reports any other instruction on stderr:
 *
 *   03h READ, 02h WRITE, 06h WREN, 05h RDSR.
 *
 * Sources, all 25LC1024 datasheet DS22064B:
 * - page 3, Table 1-2 "AC Characteristics": TWC = 6 ms max. The model
 *   sets WIP for TWC.
 * - page 6, Table 2-1 "Instruction Set": the instruction codes.
 * - page 7, "Read Sequence": a 24-bit address with 7 don't care MSBs;
 *   the address counter rolls over from 1FFFFh to 00000h.
 * - page 8, 2.2 "Write Sequence": WEL must be 1; past the end of the
 *   256-byte page the address wraps to the start of the page; the write
 *   starts only when CS goes high after bit D0 of a data byte; a read of
 *   the array is not possible during the write cycle; WEL is 0 after it.
 * - page 9, Figure 2-3 "Page Write Sequence": up to 256 data bytes.
 * - page 10, 2.3 "Write Enable (WREN) and Write Disable (WRDI)": WEL is
 *   0 after power-up; CS goes high after the 8 bits of WREN.
 * - page 11, 2.4 "Read Status Register Instruction (RDSR)" and Table 2-2
 *   "Status Register": bit 0 WIP, bit 1 WEL; RDSR is possible during a
 *   write cycle.
 * - page 13, 2.6 "Data Protection": access to the array during a write
 *   cycle is ignored. The model reports an instruction other than RDSR
 *   while WIP is 1.
 * - page 14, 2.8 "Page Erase": the erased state is FFh. The model starts
 *   erased.
 *
 * The model ignores bytes after an instruction without address or data,
 * and repeats the status register until CS goes high; that behaviour of
 * the device is unverified. It does not model WP, the block protection
 * bits, WPEN or deep power-down.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#include "eeprom.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {
    EEPROM_OP_WRITE = 0x02,
    EEPROM_OP_READ = 0x03,
    EEPROM_OP_RDSR = 0x05,
    EEPROM_OP_WREN = 0x06,
};

#define TWC_US 6000

static int eeprom_busy(const eeprom_t *e) { return e->avr->cycle < e->busy_until; }

/* e->bytes - 3 data bytes from address bits 7-0 on, at most a page. */
static void eeprom_write(eeprom_t *e)
{
    int count = (e->bytes - 3 < EEPROM_PAGE) ? e->bytes - 3 : EEPROM_PAGE;

    for (int i = 0; i < count; i++) {
        uint32_t address = (e->address & ~0xFFu) | ((e->address + i) & 0xFF);
        e->mem[address & (EEPROM_SIZE - 1)] = e->page[address & 0xFF];
    }
    e->busy_until = e->avr->cycle + (avr_cycle_count_t)TWC_US * e->avr->frequency / 1000000;
    e->wel = 0;
}

static void eeprom_select(void *param, int selected)
{
    eeprom_t *e = (eeprom_t *)param;

    if (selected) {
        e->phase = EEPROM_COMMAND;
        e->command = 0;
        e->address = 0;
        e->bytes = 0;
        return;
    }

    int complete = e->bus.in_bits == 0;
    if (e->command == EEPROM_OP_WREN && complete && e->bytes == 0) {
        e->wel = 1;
    } else if (e->phase == EEPROM_WRITE && complete && e->wel && e->bytes > 3) {
        eeprom_write(e);
    }
    e->command = 0;
}

static void eeprom_command(eeprom_t *e, uint8_t command)
{
    e->command = command;
    e->phase = EEPROM_IGNORE;
    if (eeprom_busy(e) && command != EEPROM_OP_RDSR) {
        e->command = 0;
        e->errors++;
        fprintf(stderr, "eeprom: instruction %02Xh while WIP\n", command);
    } else if (command == EEPROM_OP_WREN) {
        /* WEL is set when CS goes high. */
    } else if (command == EEPROM_OP_RDSR) {
        e->phase = EEPROM_STATUS;
    } else if (command == EEPROM_OP_READ || command == EEPROM_OP_WRITE) {
        e->phase = EEPROM_ADDRESS;
    } else {
        e->errors++;
        fprintf(stderr, "eeprom: unsupported instruction %02Xh\n", command);
    }
}

static void eeprom_byte_in(void *param, uint8_t byte)
{
    eeprom_t *e = (eeprom_t *)param;

    if (e->phase == EEPROM_COMMAND) {
        eeprom_command(e, byte);
        return;
    }

    int index = e->bytes++;
    switch (e->phase) {
        case EEPROM_ADDRESS:
            e->address = (e->address << 8) | byte;
            if (index == 2) {
                e->phase = (e->command == EEPROM_OP_WRITE) ? EEPROM_WRITE : EEPROM_READ;
            }
            break;

        case EEPROM_WRITE:
            e->page[(e->address + index - 3) & 0xFF] = byte;
            break;

        default:
            /* Bytes the host clocks while the EEPROM drives SO. */
            break;
    }
}

static int eeprom_byte_out(void *param)
{
    eeprom_t *e = (eeprom_t *)param;

    if (e->phase == EEPROM_STATUS) {
        return (e->wel << 1) | eeprom_busy(e);
    }
    if (e->phase == EEPROM_READ) {
        return e->mem[e->address++ & (EEPROM_SIZE - 1)];
    }
    return -1;
}

int eeprom_init(eeprom_t *e, avr_t *avr, char port, int cs_pin, int hold_pin)
{
    qpi_device_t device = {.select = eeprom_select,
                           .byte_in = eeprom_byte_in,
                           .byte_out = eeprom_byte_out,
                           .param = e};

    memset(e, 0, sizeof(*e));
    e->avr = avr;
    e->mem = (uint8_t *)malloc(EEPROM_SIZE);
    if (!e->mem) {
        return -1;
    }
    memset(e->mem, 0xFF, EEPROM_SIZE);
    qpi_init(&e->bus, avr, port, cs_pin, hold_pin, device);
    return 0;
}

void eeprom_release(eeprom_t *e)
{
    free(e->mem);
    e->mem = NULL;
}

int eeprom_load_image(eeprom_t *e, const char *path)
{
    FILE *file = fopen(path, "rb");
    if (!file) {
        return -1;
    }

    size_t count = fread(e->mem, 1, EEPROM_SIZE, file);
    int failed = ferror(file);
    fclose(file);
    return (failed || count == 0) ? -1 : 0;
}

void eeprom_set_byte(eeprom_t *e, uint32_t address, uint8_t value)
{
    e->mem[address & (EEPROM_SIZE - 1)] = value;
}

uint8_t eeprom_get_byte(const eeprom_t *e, uint32_t address)
{
    return e->mem[address & (EEPROM_SIZE - 1)];
}
