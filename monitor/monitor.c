/**
 * @file monitor.c
 * @brief Monitor with Commodore-style commands. The loader uploads it.
 *
 * The state is in locals of main.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#include "command.h"
#include "miercomputer.h"

#define BYTE(address) (*(volatile unsigned char *)(address))
#define MAX_BYTES     32

static const char help[] = "m a [b]     show a - b                    m 0 3f\r\n"
                           "w a x...    write bytes x from a          w 100 12 34 56\r\n"
                           "f a b x     fill a - b with x             f 0 ff 0\r\n"
                           "t a b c     copy a - b to c               t 0 ff 1000\r\n"
                           "h a b x...  hunt a - b for bytes x        h 0 ffff 12 34\r\n"
                           "g a         go to a                       g 804000\r\n";

/* Writes the low `digits` hex digits of value. */
static void put_hex(unsigned value, int digits)
{
    for (int i = digits; i < 8; i++) {
        value <<= 4;
    }
    for (; digits > 0; digits--) {
        putchar("0123456789ABCDEF"[value >> 28]);
        value <<= 4;
    }
}

static void show(unsigned a, unsigned b)
{
    while (a <= b) {
        put_hex(a, 8);
        putchar(' ');
        for (int i = 0; i < 16 && a <= b; i++, a++) {
            putchar(' ');
            put_hex(BYTE(a), 2);
        }
        put_str("\r\n");
    }
}

static void copy(unsigned a, unsigned b, unsigned to)
{
    if (to > a) {
        for (unsigned i = b - a + 1; i-- > 0;) {
            BYTE(to + i) = BYTE(a + i);
        }
    } else {
        for (; a <= b; a++) {
            BYTE(to++) = BYTE(a);
        }
    }
}

/* Writes the address of each match of the n bytes that starts in a - b. */
static void hunt(unsigned a, unsigned b, const unsigned char *bytes, int n)
{
    for (; a <= b; a++) {
        int i = 0;
        while (i < n && BYTE(a + i) == bytes[i]) {
            i++;
        }
        if (i == n) {
            put_hex(a, 8);
            putchar(' ');
        }
    }
    put_str("\r\n");
}

static void execute(const char *p)
{
    unsigned char bytes[MAX_BYTES];
    unsigned a, b, c;
    int n = 0;

    switch (*p++) {
        case 'm':
            if (!parse(&p, &a)) {
                break;
            }
            if (!parse(&p, &b)) {
                b = a + 0xFF;
            }
            show(a, b);
            return;
        case 'w':
            if (!parse(&p, &a)) {
                break;
            }
            while (parse(&p, &c)) {
                BYTE(a++) = (unsigned char)c;
            }
            return;
        case 'f':
            if (!parse(&p, &a) || !parse(&p, &b) || !parse(&p, &c)) {
                break;
            }
            for (; a <= b; a++) {
                BYTE(a) = (unsigned char)c;
            }
            return;
        case 't':
            if (!parse(&p, &a) || !parse(&p, &b) || !parse(&p, &c) || b < a) {
                break;
            }
            copy(a, b, c);
            return;
        case 'h':
            if (!parse(&p, &a) || !parse(&p, &b)) {
                break;
            }
            while (n < MAX_BYTES && parse(&p, &c)) {
                bytes[n++] = (unsigned char)c;
            }
            if (n == 0) {
                break;
            }
            hunt(a, b, bytes, n);
            return;
        case 'g':
            if (!parse(&p, &a)) {
                break;
            }
            ((void (*)(void))a)();
            return;
        case '?':
            put_str(help);
            return;
        default:
            break;
    }
    put_str("?\r\n");
}

int main(void)
{
    char line[LINE_SIZE];

    put_str("MierComputer monitor, ? for help\r\n");
    for (;;) {
        int c = getchar();
        if (c != '\r' && c != '\n') {
            read_line(line, c);
            execute(line);
        }
    }
}
