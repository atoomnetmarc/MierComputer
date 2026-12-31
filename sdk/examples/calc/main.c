/**
 * @file main.c
 * @brief Reads two numbers and writes their sum, difference, product and
 * quotient. An empty line stops the program.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#include "miercomputer.h"

static void result(const char *op, int value)
{
    put_str("a ");
    put_str(op);
    put_str(" b = ");
    put_int(value);
    putchar('\n');
}

int main(void)
{
    int a;
    int b;

    put_str("MierComputer calculator. Empty line to stop.\n");
    for (;;) {
        put_str("a = ");
        if (!get_int(&a)) {
            return 0;
        }
        put_str("b = ");
        if (!get_int(&b)) {
            return 0;
        }
        result("+", a + b);
        result("-", a - b);
        result("*", a * b);
        if (b == 0) {
            put_str("division by zero\n");
        } else {
            put_str("a / b = ");
            put_int(a / b);
            put_str(", remainder ");
            put_int(a % b);
            putchar('\n');
        }
    }
}
