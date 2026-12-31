/**
 * @file crt.S
 * @brief Start of the RISC-V program at ROM_ORIGIN. The emulator sets sp to the
 * end of the RAM. The RAM is zero at start, so .bss needs no clear.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

    .section .text.start
    .globl _start
_start:
    call main
    lui t0, 0xFF000
    sb zero, 1(t0) /* HALT */
