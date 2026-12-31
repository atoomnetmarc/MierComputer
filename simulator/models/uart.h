/**
 * @file uart.h
 * @brief Functional model of the bit-banged UART of the AT90S1200 platform.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef MIER_UART_H
#define MIER_UART_H

#include "sim_avr.h"
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* interpreter/platform/defs.inc. */
#define UART_PORT   'B'
#define UART_RX_PIN 5
#define UART_TX_PIN 7

#define UART_FIFO_SIZE 256

typedef struct uart_fifo_t {
    uint8_t data[UART_FIFO_SIZE];
    unsigned head;
    unsigned tail;
} uart_fifo_t;

typedef struct uart_t {
    avr_t *avr;
    avr_irq_t *rx_irq; /* driven by this model */
    avr_irq_t *tx_irq; /* driven by the AVR */
    uint32_t bit_cycles;

    int tx_last;
    int tx_active;
    int tx_bit;
    uint8_t tx_byte;

    int rx_active;
    int rx_bit;
    uint8_t rx_byte;

    uart_fifo_t host_in;  /* host -> AVR */
    uart_fifo_t host_out; /* AVR -> host */

    int pty_master;
    int pty_slave;
    int errors; /* frames without stop bit, FIFO overruns */
} uart_t;

void uart_init(uart_t *u, avr_t *avr, int baud);
void uart_release(uart_t *u);
int uart_open_pty(uart_t *u, char *slave_name, size_t name_size);
int uart_host_send(uart_t *u, uint8_t byte);
int uart_host_recv(uart_t *u);

#ifdef __cplusplus
};
#endif

#endif /* MIER_UART_H */
