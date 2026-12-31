/**
 * @file command.c
 * @brief Line input and hex parsing of the loader and the monitor.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#include "command.h"
#include "miercomputer.h"

int hex_digit(int c)
{
    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    c |= 0x20;
    if (c >= 'a' && c <= 'f') {
        return c - 'a' + 10;
    }
    return -1;
}

int parse(const char **p, unsigned *value)
{
    const char *s = *p;
    int digits = 0;

    while (*s == ' ') {
        s++;
    }
    *value = 0;
    for (int d; (d = hex_digit(*s)) >= 0; s++, digits++) {
        *value = *value << 4 | (unsigned)d;
    }
    *p = s;
    return digits > 0;
}

void read_line(char *line, int c)
{
    int n = 0;

    while (c != '\r' && c != '\n') {
        if ((c == '\b' || c == 0x7F) && n > 0) {
            n--;
            put_str("\b \b");
        } else if (c >= ' ' && c < 0x7F && n < LINE_SIZE - 1) {
            line[n++] = (char)c;
            putchar(c);
        }
        c = getchar();
    }
    line[n] = 0;
    put_str("\r\n");
}
