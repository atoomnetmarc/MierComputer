/**
 * @file miercomputer.c
 * @brief Console functions of MierComputer for miercomputer-tcc.
 *
 * The number functions use subtraction and shifts, not / and *: each
 * division or multiplication calls the runtime library and costs up to
 * 1 M cycles.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#include "miercomputer.h"

int putchar(int c)
{
    UART_TX = (unsigned char)c;
    return c;
}

int getchar(void) { return UART_RX; }

void put_str(const char *s)
{
    while (*s) {
        UART_TX = *s++;
    }
}

void put_int(int n)
{
    static const unsigned powers[] = {1000000000, 100000000, 10000000, 1000000, 100000,
                                      10000,      1000,      100,      10,      1};
    unsigned u = n < 0 ? 0U - (unsigned)n : (unsigned)n;
    int started = 0;

    if (n < 0) {
        putchar('-');
    }
    for (int i = 0; i < 10; i++) {
        char digit = '0';
        while (u >= powers[i]) {
            u -= powers[i];
            digit++;
        }
        if (digit != '0' || started || i == 9) {
            putchar(digit);
            started = 1;
        }
    }
}

int get_int(int *n)
{
    unsigned u = 0;
    int negative = 0;
    int digits = 0;
    int c;

    while ((c = getchar()) != '\r' && c != '\n') {
        if (c == '-' && !negative && !digits) {
            negative = 1;
        } else if (c >= '0' && c <= '9') {
            u = (u << 3) + (u << 1) + (unsigned)(c - '0');
            digits++;
        } else {
            continue;
        }
        putchar(c);
    }
    putchar('\n');
    *n = (int)(negative ? 0U - u : u);
    return digits > 0;
}
