/**
 * @file miercomputer.h
 * @brief I/O registers and console functions of MierComputer for
 * miercomputer-tcc.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef MIERCOMPUTER_H
#define MIERCOMPUTER_H

/* docs/isa.md, A.2 "I/O Registers". */
#define UART_TX     (*(volatile unsigned char *)0xFF000000)
#define HALT        (*(volatile unsigned char *)0xFF000001)
#define UART_RX     (*(volatile unsigned char *)0xFF000002)
#define UART_STATUS (*(volatile unsigned char *)0xFF000003)
#define LED         (*(volatile unsigned char *)0xFF000004)
#define EEPROM_CS   (*(volatile unsigned char *)0xFF000008)
#define EEPROM_DATA (*(volatile unsigned char *)0xFF000009)
#define GPIO        (*(volatile unsigned char *)0xFF000010)
#define GPIO_DIR    (*(volatile unsigned char *)0xFF000011)

/* Writes c to the UART and returns c. */
int putchar(int c);
/* Waits for a byte from the UART and returns it. */
int getchar(void);
/* Writes s to the UART, without a newline. */
void put_str(const char *s);
/* Writes n in decimal. */
void put_int(int n);
/* Reads a decimal number with an optional '-' up to Enter, with echo.
   Returns 0 for an empty line, otherwise 1 and the number in *n. */
int get_int(int *n);

#endif /* MIERCOMPUTER_H */
