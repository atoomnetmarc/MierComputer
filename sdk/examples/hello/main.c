/**
 * @file main.c
 * @brief Writes "Hello, world!" to the UART.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#include "miercomputer.h"

int main(void)
{
    put_str("Hello, world!\n");
    return 0;
}
