/**
 * @file tcc_hello.c
 * @brief Hello program for the miercomputer target of TinyCC.
 *
 * Writes the string of tests/hello.s to the UART: a string in .data, a
 * pointer, a loop, a call and st to I/O. The host compiler compiles it
 * with -DHOST for the expected output.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#ifdef HOST
#include <stdio.h>
#define PUT(c) putchar(c)
#else
#define PUT(c) (*(volatile char *)0xFF000000 = (char)(c))
#endif

char msg[] = "Hello, world!\n";

static void puts_uart(const char *s)
{
    while (*s) {
        PUT(*s++);
    }
}

int main(void)
{
    puts_uart(msg);
    return 0;
}
