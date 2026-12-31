/**
 * @file main.c
 * @brief Sets the mode of one GPIO pin per step and writes the levels of
 * GPIO4 - GPIO0. An empty line stops the program.
 *
 * GPIO_DIR is write-only and a read of GPIO gives the pin levels, not the
 * written bits. The program therefore keeps a copy of both registers.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#include "miercomputer.h"

int main(void)
{
    static const unsigned char bits[] = {1, 2, 4, 8, 16};
    unsigned char out = 0;
    unsigned char dir = 0;
    int pin;
    int mode;

    put_str("MierComputer GPIO. Empty line to stop.\n");
    for (;;) {
        put_str("pin = ");
        if (!get_int(&pin)) {
            return 0;
        }
        put_str("mode (0 low, 1 high, 2 input, 3 input with pull-up) = ");
        if (!get_int(&mode)) {
            return 0;
        }
        if (pin < 0 || pin > 4 || mode < 0 || mode > 3) {
            put_str("pin 0 - 4, mode 0 - 3\n");
            continue;
        }
        unsigned char bit = bits[pin];
        out = mode & 1 ? out | bit : out & ~bit;
        dir = mode < 2 ? dir | bit : dir & ~bit;
        GPIO = out;
        GPIO_DIR = dir;

        put_str("GPIO4-0 = ");
        for (unsigned char mask = 16; mask; mask >>= 1) {
            putchar(GPIO & mask ? '1' : '0');
        }
        putchar('\n');
    }
}
