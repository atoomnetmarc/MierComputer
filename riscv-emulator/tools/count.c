/**
 * @file count.c
 * @brief Counts the instructions that the RISC-V program in rom[] executes
 * between its first and its last byte to the UART, on the host.
 *
 * ../../simulator/tools/bench.c measures the time between the same bytes. The
 * RISC-V emulator library executes the program. A page of the host at
 * MIERCOMPUTER_IO_ORIGIN takes the place of the I/O registers. The program
 * gets no input.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#include <RiscvEmulator.h>
#include <stdio.h>
#include <sys/mman.h>

/* The RISC-V program. */
const uint8_t rom[] = {
#include "rom.inc"
};

uint8_t ram[RAM_LENGTH];

int main(void)
{
    RiscvEmulatorState_t state;
    unsigned long long count = 0;
    unsigned long long last = 0;
    int sent = 0;
    /* docs/isa.md, A.2: UART_TX is register 0 and HALT register 1. */
    volatile uint8_t *io = mmap((void *)MIERCOMPUTER_IO_ORIGIN, 4096, PROT_READ | PROT_WRITE,
                                MAP_PRIVATE | MAP_ANONYMOUS | MAP_FIXED_NOREPLACE, -1, 0);

    if (io == MAP_FAILED) {
        perror("count: mmap");
        return 1;
    }
    RiscvEmulatorInit(&state, RAM_LENGTH);
    /* The program and the emulator write HALT; 0xFF and 0 mean no write. */
    io[1] = 0xFF;
    while (io[1] == 0xFF) {
        io[0] = 0;
        RiscvEmulatorLoop(&state);
        if (io[0]) {
            last = count;
        }
        if (sent) {
            count++;
        }
        sent |= io[0];
    }
    printf("%llu\n", last);
    return 0;
}
