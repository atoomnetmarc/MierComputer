/**
 * @file RiscvEmulatorImplementationSpecific.h
 * @brief Memory map and traps of the RISC-V emulator on MierComputer.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#include <stdbool.h>
#include <stdint.h>

#include <RiscvEmulatorDefine.h>
#include <RiscvEmulatorType.h>

#ifndef RiscvEmulatorImplementationSpecific_H_
#define RiscvEmulatorImplementationSpecific_H_

/* RISC-V RAM in the MierComputer SRAM. The stack starts at its end. */
#define RAM_LENGTH 4096

/* The MierComputer I/O registers, also at the same address for RISC-V. */
#define MIERCOMPUTER_IO_ORIGIN 0xFF000000
#define HALT                   (*(volatile uint8_t *)0xFF000001)

extern const uint8_t rom[];
extern uint8_t ram[];

/**
 * Copies length bytes from source to destination. A copy of 4 bytes, such
 * as an instruction fetch, is one 32-bit access.
 */
static inline void copy(void *destination, const void *source, uint8_t length)
{
    uint8_t *d = destination;
    const uint8_t *s = source;
    if (length == 4) {
        *(uint32_t *)d = *(const uint32_t *)s;
        return;
    }
    while (length--) {
        *d++ = *s++;
    }
}

/**
 * Loads bytes from emulator to RISC-V.
 *
 * @param address The byte address in memory.
 * @param destination The destination address to copy the data to.
 * @param length The length in bytes of the data.
 * @return true when the address is mapped, false otherwise.
 */
static inline bool RiscvEmulatorLoad(uint32_t address, void *destination, uint8_t length)
{
    if (address >= MIERCOMPUTER_IO_ORIGIN) {
        *(uint8_t *)destination = *(volatile uint8_t *)address;
        return true;
    }

    if (address >= RAM_ORIGIN) {
        copy(destination, ram + (address - RAM_ORIGIN), length);
        return true;
    }

    if (address >= ROM_ORIGIN) {
        copy(destination, rom + (address - ROM_ORIGIN), length);
        return true;
    }

    return false;
}

/**
 * Stores bytes from RISC-V to emulator.
 *
 * @param address The byte address in memory.
 * @param source The source address to copy the data from.
 * @param length The length in bytes of the data.
 * @return true when the address is mapped, false otherwise.
 */
static inline bool RiscvEmulatorStore(uint32_t address, const void *source, uint8_t length)
{
    if (address >= MIERCOMPUTER_IO_ORIGIN) {
        *(volatile uint8_t *)address = *(const uint8_t *)source;
        return true;
    }

    if (address >= RAM_ORIGIN) {
        copy(ram + (address - RAM_ORIGIN), source, length);
        return true;
    }

    return false;
}

/**
 * Stops at an instruction that is not recognized. The instruction is in
 * state->instruction.value.
 */
static inline void RiscvEmulatorIllegalInstruction(RiscvEmulatorState_t *state)
{
    (void)state;
    HALT = 1;
}

/**
 * Stops at an ECALL.
 */
static inline void RiscvEmulatorHandleECALL(RiscvEmulatorState_t *state)
{
    (void)state;
    HALT = 1;
}

/**
 * Stops at an EBREAK.
 */
static inline void RiscvEmulatorHandleEBREAK(RiscvEmulatorState_t *state)
{
    (void)state;
    HALT = 1;
}

#endif
