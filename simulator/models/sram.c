/**
 * @file sram.c
 * @brief Functional model of the 23LC1024 128 KiB SPI/SQI SRAM.
 *
 * The model implements the instructions of the MierComputer design in
 * Sequential mode and reports any other instruction on stderr:
 *
 *   SPI: 03h READ, 02h WRITE, 38h EQIO, FFh RSTIO.
 *   SQI: 03h READ (one dummy byte), 02h WRITE, FFh RSTIO.
 *
 * Sources, all 23LC1024 datasheet DS20005142E:
 * - page 5, 2.2 "Modes of Operation" and page 10, 2.5 "Read Mode
 *   Register Instruction (RDMR)": Sequential mode is the default; the
 *   address counter rolls over from 1FFFFh to 00000h.
 * - page 5, 2.3 "Read Sequence" and 2.4 "Write Sequence": the
 *   instruction, then a 24-bit address with 7 don't care MSBs, then the
 *   data.
 * - page 6, Table 2-1 "Instruction Set": the instruction codes.
 * - page 11, 2.7 "Power-On State" and page 14, 4.1 "Dual Interface
 *   Mode": the device starts in SPI mode, and an MCU reset does not
 *   reset the SRAM mode.
 * - page 16, Figure 4-4 "Enter SQI Mode (EQIO) from SPI Mode" and
 *   Figure 4-5 "Byte Read Mode SQI": a dummy byte follows the address.
 *   Page 17, Figure 4-6 "Byte Write Mode SQI": no dummy byte.
 * - page 17, 4.3 "Exit SDI or SQI Mode" and page 18, Figure 4-8: RSTIO
 *   in the current bus mode returns to SPI mode.
 *
 * The model ignores bytes after an instruction without address or data;
 * that behaviour of the device is unverified. The MODE register, SDI
 * mode and HOLD are not modelled. The array starts with zeros.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#include "sram.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {
    SRAM_OP_WRITE = 0x02,
    SRAM_OP_READ = 0x03,
    SRAM_OP_EQIO = 0x38,
    SRAM_OP_RSTIO = 0xFF,
};

static void sram_select(void *param, int selected)
{
    sram_t *s = (sram_t *)param;
    s->phase = SRAM_COMMAND;
}

static void sram_command(sram_t *s, uint8_t command)
{
    int sqi = s->bus.qpi;

    s->command = command;
    s->phase = SRAM_IGNORE;
    if (command == SRAM_OP_RSTIO) {
        qpi_set_mode(&s->bus, 0);
    } else if (!sqi && command == SRAM_OP_EQIO) {
        qpi_set_mode(&s->bus, 1);
    } else if (command == SRAM_OP_READ || command == SRAM_OP_WRITE) {
        s->address = 0;
        s->address_bytes = 0;
        s->phase = SRAM_ADDRESS;
    } else {
        s->errors++;
        fprintf(stderr, "sram: unsupported instruction %02Xh in %s mode\n", command,
                sqi ? "SQI" : "SPI");
    }
}

static void sram_byte_in(void *param, uint8_t byte)
{
    sram_t *s = (sram_t *)param;

    switch (s->phase) {
        case SRAM_COMMAND:
            sram_command(s, byte);
            break;

        case SRAM_ADDRESS:
            s->address = (s->address << 8) | byte;
            if (++s->address_bytes == 3) {
                if (s->command == SRAM_OP_WRITE) {
                    s->phase = SRAM_WRITE;
                } else {
                    s->phase = SRAM_READ;
                    qpi_set_wait(&s->bus, s->bus.qpi ? 2 : 0);
                }
            }
            break;

        case SRAM_WRITE:
            s->mem[s->address++ & (SRAM_SIZE - 1)] = byte;
            break;

        default:
            /* Bytes after an instruction without data, or while the SRAM drives the bus. */
            break;
    }
}

static int sram_byte_out(void *param)
{
    sram_t *s = (sram_t *)param;
    if (s->phase != SRAM_READ) {
        return -1;
    }
    return s->mem[s->address++ & (SRAM_SIZE - 1)];
}

int sram_init(sram_t *s, avr_t *avr, char port, int cs_pin)
{
    qpi_device_t device = {
        .select = sram_select, .byte_in = sram_byte_in, .byte_out = sram_byte_out, .param = s};

    memset(s, 0, sizeof(*s));
    s->mem = (uint8_t *)calloc(SRAM_SIZE, 1);
    if (!s->mem) {
        return -1;
    }
    qpi_init(&s->bus, avr, port, cs_pin, -1, device);
    return 0;
}

void sram_release(sram_t *s)
{
    free(s->mem);
    s->mem = NULL;
}

uint8_t sram_get_byte(const sram_t *s, uint32_t address)
{
    return s->mem[address & (SRAM_SIZE - 1)];
}

void sram_set_byte(sram_t *s, uint32_t address, uint8_t value)
{
    s->mem[address & (SRAM_SIZE - 1)] = value;
}

int sram_in_sqi_mode(const sram_t *s) { return s->bus.qpi; }
