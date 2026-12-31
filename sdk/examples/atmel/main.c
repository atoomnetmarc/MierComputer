/**
 * @file main.c
 * @brief Writes a short history of Atmel and the AT90S1200, and its length.
 * The text alone is larger than the 1 KiB flash of the AT90S1200. After each
 * line, the program waits about 2.5 s, so that a human can read along. Each
 * line that is not blank starts with the number of text bytes before it.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#include "miercomputer.h"

static const char text[] =
    "A short history of Atmel and the AT90S1200\n"
    "\n"
    /* Sources: https://en.wikipedia.org/wiki/Atmel
     *          https://www.edn.com/the-quiet-man/
     *          https://www.infoworld.com/article/2183348/chip-maker-atmel-fires-four-execs-including-founder.html
     *          https://www.computerhistory.org/collections/catalog/102746703 */
    "In 1984, George Perlegos founded Atmel in San Jose, California,\n"
    "together with his brother Gust and T.C. Wu. George had worked in the\n"
    "memory group of Intel in the 1970s, where he co-invented the 2708\n"
    "EPROM and created the 2716. Before Atmel, he co-founded Seeq\n"
    "Technology to make EPROM memory. The name Atmel is an acronym for\n"
    "\"advanced technology for memory and logic\".\n"
    "\n"
    /* Source: https://en.wikipedia.org/wiki/Atmel */
    "Atmel started as a fabless company with little capital. Sanyo and\n"
    "General Instrument made its wafers. Its first memory products used\n"
    "less power than those of its competitors. In 1989, Atmel bought a\n"
    "fabrication plant from Honeywell in Colorado Springs. More plants in\n"
    "Europe followed in the 1990s.\n"
    "\n"
    /* Source: https://en.wikipedia.org/wiki/Atmel */
    "In 1994, Atmel made its first flash microcontroller, based on the\n"
    "Intel 8051. Flash memory let users erase and program the chip again\n"
    "in the circuit.\n"
    "\n"
    /* Sources: https://en.wikipedia.org/wiki/AVR_microcontrollers
     *          https://d1.amobbs.com/bbs_upload782111/files_1/armok0117482.pdf
     *          (Atmel MCU Training - Asia 2004) */
    "At the same time in Trondheim, Norway, two students at the Norwegian\n"
    "Institute of Technology, Alf-Egil Bogen and Vegard Wollan, designed a\n"
    "new 8-bit RISC processor. They started the project around 1991 under\n"
    "the name uRISC, and continued it at Nordic VLSI, now Nordic\n"
    "Semiconductor. They worked closely with the compiler writers of IAR\n"
    "Systems, so that C code compiles to an efficient set of instructions.\n"
    "Atmel bought the design and set up Atmel Norway, where Bogen and\n"
    "Wollan continued their work. The new architecture got the name AVR.\n"
    "Atmel says that AVR is not an acronym, but many people read it as\n"
    "\"Alf and Vegard's RISC\".\n"
    "\n"
    /* Source: https://commons.wikimedia.org/wiki/File:AVR-prototype-demo.jpg */
    "The first AVR prototype demo board is small: a prototype die in a\n"
    "ceramic package, four red LEDs, a push button and a coin cell.\n"
    "\n"
    /* Sources: Atmel MCU Training - Asia 2004 (above)
     *          https://en.wikipedia.org/wiki/AVR_microcontrollers, STK200 table
     *          AT90S1200 datasheet 0838H */
    "In 1997, Atmel released the first AVR: the AT90S1200. It has 32\n"
    "general purpose registers, 1 KiB of flash memory for the program,\n"
    "64 bytes of EEPROM and no RAM at all. It runs at up to 12 MHz and\n"
    "comes in a 20-pin package.\n"
    "\n"
    /* Source: https://en.wikipedia.org/wiki/Atmel */
    "Many more AVR chips followed, from the small ATtiny to the ATmega.\n"
    "In 2016, Microchip Technology bought Atmel for about 3.56 billion\n"
    "US dollars, and the AVR line continues under the Microchip name.\n"
    "\n"
    "This text is longer than 1 KiB, so the AT90S1200 cannot hold the\n"
    "program that prints it.\n";

/* Passes of wait_line. 0 removes the wait. */
#ifndef WAIT_PASSES
#define WAIT_PASSES 27548
#endif

/* Waits about 2.5 s: one pass takes about 1089 cycles at 12 MHz, measured in simavr. */
static void wait_line(void)
{
    for (volatile unsigned i = 0; i < WAIT_PASSES; i++) {
    }
}

/* Writes n right-aligned in 4 columns and 2 spaces. Comparisons instead of /, see miercomputer.c.
 */
static void put_offset(int n)
{
    if (n < 1000) {
        putchar(' ');
    }
    if (n < 100) {
        putchar(' ');
    }
    if (n < 10) {
        putchar(' ');
    }
    put_int(n);
    put_str("  ");
}

int main(void)
{
    for (const char *p = text; *p; p++) {
        if ((p == text || p[-1] == '\n') && *p != '\n') {
            put_offset(p - text);
        }
        putchar(*p);
        /* A blank line follows at once. */
        if (*p == '\n' && p[1] != '\n') {
            wait_line();
        }
    }
    put_int(sizeof(text) - 1);
    put_str(" bytes of text.\n");
    return 0;
}
