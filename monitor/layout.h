/**
 * @file layout.h
 * @brief EEPROM and SRAM layout of the boot stage, the loader, the monitor
 * and the program slot.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef LAYOUT_H
#define LAYOUT_H

/* EEPROM: boot stage at the reset vector, loader image, program slot. */
#define BOOT_EEPROM   0x00800000
#define LOADER_EEPROM 0x00801000
#define SLOT          0x00804000
#define EEPROM_END    0x00820000

/* SRAM: the monitor and the loader run here; below them, SRAM is free for
   programs. */
#define MONITOR_RAM 0x00018000
#define LOADER_RAM  0x0001C000

#endif /* LAYOUT_H */
