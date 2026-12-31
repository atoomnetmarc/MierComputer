/**
 * @file uart.c
 * @brief Functional model of the bit-banged UART of the AT90S1200 platform.
 *
 * TX is open drain with an external pull-up (platform.c). The model
 * decodes 8N1 frames from the falling edge of TX, samples each bit at its
 * centre and reports a frame without a stop bit. RX is driven by the
 * model: high when idle, and 8N1 frames with a stop bit of a full bit
 * time. Host bytes travel through two 256-byte FIFOs. A PTY, when
 * opened, bridges the FIFOs to a host terminal.
 *
 * All model code runs in the simavr thread: a cycle timer serves the
 * FIFOs and the non-blocking PTY.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#include "uart.h"
#include "avr_ioport.h"
#include "sim_cycle_timers.h"
#include "sim_time.h"
#include <fcntl.h>
#include <pty.h>
#include <stdio.h>
#include <string.h>
#include <termios.h>
#include <unistd.h>

/* Delay between two checks of the host FIFOs and the PTY. */
#define UART_POLL_CYCLES 1000

static int fifo_full(const uart_fifo_t *f) { return f->head - f->tail == UART_FIFO_SIZE; }

static int fifo_empty(const uart_fifo_t *f) { return f->head == f->tail; }

static int fifo_push(uart_fifo_t *f, uint8_t byte)
{
    if (fifo_full(f)) {
        return -1;
    }
    f->data[f->head++ % UART_FIFO_SIZE] = byte;
    return 0;
}

static int fifo_pop(uart_fifo_t *f)
{
    if (fifo_empty(f)) {
        return -1;
    }
    return f->data[f->tail++ % UART_FIFO_SIZE];
}

static void uart_error(uart_t *u, const char *message, uint8_t byte)
{
    u->errors++;
    fprintf(stderr, "uart: %s %02Xh\n", message, byte);
}

static avr_cycle_count_t uart_tx_sample(avr_t *avr, avr_cycle_count_t when, void *param)
{
    uart_t *u = (uart_t *)param;
    int bit = u->tx_irq->value & 1;

    if (u->tx_bit < 8) {
        u->tx_byte |= (uint8_t)(bit << u->tx_bit++);
        return when + u->bit_cycles;
    }

    if (!bit) {
        uart_error(u, "TX frame without stop bit", u->tx_byte);
    } else if (fifo_push(&u->host_out, u->tx_byte) < 0) {
        uart_error(u, "host FIFO full, lost TX byte", u->tx_byte);
    }
    u->tx_active = 0;
    return 0;
}

static void uart_tx_hook(avr_irq_t *irq, uint32_t value, void *param)
{
    uart_t *u = (uart_t *)param;
    int bit = value & 1;

    if (!bit && u->tx_last && !u->tx_active) {
        u->tx_active = 1;
        u->tx_bit = 0;
        u->tx_byte = 0;
        avr_cycle_timer_register(u->avr, u->bit_cycles + u->bit_cycles / 2, uart_tx_sample, u);
    }
    u->tx_last = bit;
}

static avr_cycle_count_t uart_rx_drive(avr_t *avr, avr_cycle_count_t when, void *param)
{
    uart_t *u = (uart_t *)param;

    if (u->rx_bit == 9) {
        u->rx_active = 0; /* end of the stop bit */
        return 0;
    }
    avr_raise_irq(u->rx_irq, (u->rx_bit < 8) ? (u->rx_byte >> u->rx_bit) & 1 : 1);
    u->rx_bit++;
    return when + u->bit_cycles;
}

static void uart_pty_transfer(uart_t *u)
{
    uint8_t byte;

    while (!fifo_full(&u->host_in) && read(u->pty_master, &byte, 1) == 1) {
        fifo_push(&u->host_in, byte);
    }
    while (!fifo_empty(&u->host_out)) {
        byte = u->host_out.data[u->host_out.tail % UART_FIFO_SIZE];
        if (write(u->pty_master, &byte, 1) != 1) {
            break;
        }
        u->host_out.tail++;
    }
}

static avr_cycle_count_t uart_poll(avr_t *avr, avr_cycle_count_t when, void *param)
{
    uart_t *u = (uart_t *)param;

    if (u->pty_master >= 0) {
        uart_pty_transfer(u);
    }
    if (!u->rx_active && !fifo_empty(&u->host_in)) {
        u->rx_byte = (uint8_t)fifo_pop(&u->host_in);
        u->rx_bit = 0;
        u->rx_active = 1;
        avr_raise_irq(u->rx_irq, 0); /* start bit */
        avr_cycle_timer_register(avr, u->bit_cycles, uart_rx_drive, u);
    }
    return when + UART_POLL_CYCLES;
}

void uart_init(uart_t *u, avr_t *avr, int baud)
{
    memset(u, 0, sizeof(*u));
    u->avr = avr;
    u->bit_cycles = avr_hz_to_cycles(avr, (uint32_t)baud);
    u->pty_master = -1;
    u->pty_slave = -1;
    u->rx_irq = avr_io_getirq(avr, AVR_IOCTL_IOPORT_GETIRQ(UART_PORT), UART_RX_PIN);
    u->tx_irq = avr_io_getirq(avr, AVR_IOCTL_IOPORT_GETIRQ(UART_PORT), UART_TX_PIN);
    u->tx_last = 1;
    avr_irq_register_notify(u->tx_irq, uart_tx_hook, u);
    avr_raise_irq(u->rx_irq, 1); /* idle */
    avr_cycle_timer_register(avr, UART_POLL_CYCLES, uart_poll, u);
}

void uart_release(uart_t *u)
{
    avr_cycle_timer_cancel(u->avr, uart_poll, u);
    avr_cycle_timer_cancel(u->avr, uart_tx_sample, u);
    avr_cycle_timer_cancel(u->avr, uart_rx_drive, u);
    avr_irq_unregister_notify(u->tx_irq, uart_tx_hook, u);
    if (u->pty_master >= 0) {
        close(u->pty_master);
        close(u->pty_slave);
    }
    u->pty_master = -1;
    u->pty_slave = -1;
}

/*
 * The model keeps the slave open, so the PTY keeps its raw settings and
 * buffers output until a terminal opens the slave.
 */
int uart_open_pty(uart_t *u, char *slave_name, size_t name_size)
{
    int master;
    int slave;
    struct termios tio;

    if (openpty(&master, &slave, NULL, NULL, NULL) < 0) {
        return -1;
    }
    int failed = tcgetattr(slave, &tio) < 0;
    if (!failed) {
        cfmakeraw(&tio);
        failed = tcsetattr(slave, TCSANOW, &tio) < 0 ||
                 ttyname_r(slave, slave_name, name_size) != 0 ||
                 fcntl(master, F_SETFL, fcntl(master, F_GETFL) | O_NONBLOCK) < 0;
    }
    if (failed) {
        close(master);
        close(slave);
        return -1;
    }
    u->pty_master = master;
    u->pty_slave = slave;
    return 0;
}

int uart_host_send(uart_t *u, uint8_t byte) { return fifo_push(&u->host_in, byte); }

int uart_host_recv(uart_t *u) { return fifo_pop(&u->host_out); }
