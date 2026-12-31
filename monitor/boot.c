/**
 * @file boot.c
 * @brief Boot stage at the reset vector: Enter within about 1.5 s starts
 * the loader, otherwise the program in the slot starts.
 *
 * LOADER_SIZE is the size of the loader image in bytes, from the build.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#include "layout.h"
#include "miercomputer.h"

/* Polls of UART_STATUS in about 1.5 s: one poll takes about 1140 cycles
   at 12 MHz, measured in simavr. */
#define WAIT_POLLS 15750

/* The bytes of the loader image for each dot that shows the progress of the copy. */
#define DOTS      16
#define DOT_BYTES ((LOADER_SIZE + DOTS - 1) / DOTS)

/* 25LC1024 instruction (DS22064B, page 6, Table 2-1 "Instruction Set") */
#define READ 0x03

/* The boot stage does not link sdk/miercomputer.c, so that it fits in 4 KB. */
static void put_message(const char *s)
{
    while (*s) {
        UART_TX = (unsigned char)*s++;
    }
}

static int enter_pressed(void)
{
    for (int i = 0; i < WAIT_POLLS; i++) {
        if (UART_STATUS & 1) {
            int c = UART_RX;
            if (c == '\r' || c == '\n') {
                return 1;
            }
        }
    }
    return 0;
}

int main(void)
{
    put_message("Press enter now to start the loader.\r\n");
    if (enter_pressed()) {
        unsigned char *to = (unsigned char *)LOADER_RAM;
        put_message("Copying the loader to SRAM");
        EEPROM_CS = 1;
        EEPROM_DATA = READ;
        EEPROM_DATA = (LOADER_EEPROM >> 16) & 0xFF;
        EEPROM_DATA = (LOADER_EEPROM >> 8) & 0xFF;
        EEPROM_DATA = LOADER_EEPROM & 0xFF;
        for (int d = 0; d < DOTS; d++) {
            for (int n = DOT_BYTES; n > 0; n--) {
                *to++ = EEPROM_DATA;
            }
            UART_TX = '.';
        }
        put_message("\r\n");
        ((void (*)(void))LOADER_RAM)();
    }
    ((void (*)(void))SLOT)();
    return 0;
}
