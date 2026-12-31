/*
 * @file link.ld
 * @brief Code and constants in the ROM, variables in the RAM.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

ENTRY(_start)

SECTIONS
{
    . = 0x20000000;
    .text : { *(.text.start) *(.text*) *(.rodata*) *(.srodata*) }

    . = 0x80000000;
    .data : { *(.data*) *(.sdata*) }
    .bss (NOLOAD) : { *(.bss*) *(.sbss*) *(COMMON) }
}

/* The emulator does not copy initial values to the RAM. */
ASSERT(SIZEOF(.data) == 0, "A RISC-V program cannot have initialized variables.")
