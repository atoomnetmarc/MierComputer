/**
 * @file bench.c
 * @brief Measures the MierComputer instructions per second of an EEPROM image
 * on the interpreter in simavr.
 *
 * Usage: bench <main.elf> <image.bin> [<RISC-V instructions>]
 *
 * main.elf is the interpreter firmware, image.bin the EEPROM image from
 * address 0x00800000. The program gets no input. Its output goes to stdout,
 * the results go to stderr.
 *
 * An instruction starts at the label `fetched` of the interpreter. The
 * measurement runs from the first to the last byte that the program sends, so
 * that the startup does not count. A store to UART_TX takes the time of its
 * frame. The measurement leaves out these stores and their time. A program
 * without output counts from the first instruction to HALT.
 *
 * With the number of RISC-V instructions between the same two bytes, from
 * ../riscv-emulator/tools/count.c, the results include the RISC-V instructions
 * per second.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#include "platform.h"
#include "sim_avr.h"
#include "sim_elf.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* interpreter/platform/defs.inc and uart/uart.inc. */
#define FREQUENCY 12000000
#define BAUD      9600
/* More cycles than each instruction, except one that sends a frame of 10 bits. */
#define FRAME_CYCLES (FREQUENCY / BAUD * 8)
/* The AVR register with the opcode in bits 7-4 at `fetched`, interpreter/main.S. */
#define BYTE0 16

/* docs/isa.md, 2.1 "Opcode Map". */
static const char *const names[16] = {"ldi",   "mov", "ld",   "st",  "add", "adc", "or",  "xor",
                                      "unary", "br",  "jalr", "lea", "ldq", "stq", "0xE", "0xF"};

typedef struct {
    uint64_t instructions[16];
    uint64_t cycles[16];
} counts_t;

/* The logger of simavr writes to stdout. */
static void no_logger(avr_t *avr, const int level, const char *format, va_list args) {}

static void report(const counts_t *counts, const char *riscv)
{
    uint64_t instructions = 0;
    uint64_t cycles = 0;
    double seconds;

    for (int i = 0; i < 16; i++) {
        instructions += counts->instructions[i];
        cycles += counts->cycles[i];
    }
    fprintf(stderr, "%12s %6s %8s  opcode\n", "count", "%", "cycles");
    for (int i = 0; i < 16; i++) {
        if (counts->instructions[i]) {
            fprintf(stderr, "%12llu %5.1f%% %8.1f  %s\n",
                    (unsigned long long)counts->instructions[i],
                    100.0 * (double)counts->instructions[i] / (double)instructions,
                    (double)counts->cycles[i] / (double)counts->instructions[i], names[i]);
        }
    }
    seconds = (double)cycles / FREQUENCY;
    fprintf(stderr, "%llu instructions, %llu cycles, %.3f s\n", (unsigned long long)instructions,
            (unsigned long long)cycles, seconds);
    fprintf(stderr, "%.0f MierComputer instructions per second\n", (double)instructions / seconds);
    if (riscv) {
        fprintf(stderr, "%.1f RISC-V instructions per second\n",
                (double)strtoull(riscv, NULL, 10) / seconds);
    }
}

int main(int argc, char **argv)
{
    elf_firmware_t elf = {0};
    platform_t platform;
    avr_t *avr;
    counts_t counts = {0};  /* since the first frame */
    counts_t at_last = {0}; /* counts at the last frame */
    avr_cycle_count_t start = 0;
    uint32_t fetched = 0;
    int opcode = -1;
    int frames = 0;
    int state = cpu_Running;
    int byte;

    if (argc != 3 && argc != 4) {
        fprintf(stderr, "usage: %s <main.elf> <image.bin> [<RISC-V instructions>]\n", argv[0]);
        return 2;
    }
    avr_global_logger_set(no_logger);
    avr = avr_make_mcu_by_name("at90s1200");
    if (!avr || elf_read_firmware(argv[1], &elf) < 0) {
        fprintf(stderr, "cannot load %s on the at90s1200 core\n", argv[1]);
        return 1;
    }
    avr->frequency = FREQUENCY;
    avr_init(avr);
    avr_load_firmware(avr, &elf);
    for (uint32_t i = 0; i < elf.symbolcount; i++) {
        if (!strcmp(elf.symbol[i]->symbol, "fetched")) {
            fetched = elf.symbol[i]->addr;
        }
    }
    if (!fetched || platform_init(&platform, avr, BAUD) < 0 ||
        eeprom_load_image(&platform.eeprom, argv[2]) < 0) {
        fprintf(stderr, "cannot load %s\n", argv[2]);
        return 1;
    }
    while (state != cpu_Done && state != cpu_Crashed) {
        state = avr_run(avr);
        if (avr->pc == fetched) {
            if (opcode >= 0 && avr->cycle - start > FRAME_CYCLES) {
                if (!frames++) {
                    counts = (counts_t){0};
                }
                at_last = counts;
            } else if (opcode >= 0) {
                counts.instructions[opcode]++;
                counts.cycles[opcode] += avr->cycle - start;
            }
            opcode = avr->data[BYTE0] >> 4;
            start = avr->cycle;
        }
        while ((byte = uart_host_recv(&platform.uart)) >= 0) {
            putchar(byte);
        }
    }
    fflush(stdout);
    report(frames ? &at_last : &counts, argc == 4 ? argv[3] : NULL);
    platform_release(&platform);
    avr_terminate(avr);
    free(avr);
    return state == cpu_Done ? 0 : 1;
}
