/**
 * @file main.c
 * @brief Runs the RISC-V emulator with the RISC-V program in rom[].
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#include <RiscvEmulator.h>

/* The RISC-V program. */
const uint8_t rom[] = {
#include "rom.inc"
};

uint8_t ram[RAM_LENGTH];

RiscvEmulatorState_t state;

int main(void)
{
    RiscvEmulatorInit(&state, RAM_LENGTH);

    for (;;) {
        RiscvEmulatorLoop(&state);
    }
}
