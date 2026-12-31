/**
 * @file random.c
 * @brief Random numbers.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#include "random.h"

static unsigned short seed = 0x1234;

/* Galois LFSR with 16 bits. */
int next_random(void)
{
    int bit = seed & 1;

    seed >>= 1;
    if (bit) {
        seed ^= 0xB400;
    }
    return seed;
}
