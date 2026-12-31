/**
 * @file qpi.c
 * @brief Functional bit-banged SPI/SQI slave bus for simavr.
 *
 * Chip select is active low. The model samples instruction, address and
 * write data on the rising edge of the clock and drives read data on the
 * falling edge. In SPI mode the model samples SIO0 (SI) and drives SIO1
 * (SO), one bit per clock. In SQI mode the model samples and drives
 * SIO0 - SIO3, one nibble per clock. Bits are most significant first.
 *
 * An optional active-low HOLD input pauses the device: while HOLD is low
 * the model ignores the clock, and on the rising edge of HOLD it drives
 * the current output bit again. The model reports a HOLD edge while the
 * device is selected and SCK is high, and a data line that the device
 * drives while the AVR drives it too.
 *
 * Sources:
 * - 23LC1024 datasheet DS20005142E, page 12, 3.5 "Serial Clock (SCK)":
 *   SI is latched on the rising edge, SO is updated after the falling
 *   edge. Page 15, 4.0 "Dual and Quad Serial Mode": SQI transfers one
 *   nibble per clock, MSB first.
 * - 25LC1024 datasheet DS22064B, page 19, 3.5 "Serial Clock (SCK)": the
 *   same edges. Page 19, 3.6 "Hold (HOLD)": HOLD goes low and high while
 *   SCK is low; while the device is paused, SI, SCK and SO are high
 *   impedance and transitions are ignored; communication resumes where
 *   it paused.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#include "qpi.h"
#include "avr_ioport.h"
#include <stdio.h>
#include <string.h>

static void qpi_cs_hook(avr_irq_t *irq, uint32_t value, void *param)
{
    qpi_t *q = (qpi_t *)param;
    int selected = !(value & 1);

    if (selected == q->selected) {
        return;
    }
    q->selected = selected;
    q->device.select(q->device.param, selected);
    q->in_byte = 0;
    q->in_bits = 0;
    q->out_bits = 0;
    q->driving = 0;
    q->wait_clocks = 0;
}

/* Drives the bits of out_byte below out_bits + bits on the data lines. */
static void qpi_drive(qpi_t *q)
{
    int bits = q->qpi ? 4 : 1;
    uint8_t symbol = (uint8_t)((q->out_byte >> q->out_bits) & ((1u << bits) - 1));
    avr_ioport_state_t state;

    avr_ioctl(q->avr, AVR_IOCTL_IOPORT_GETSTATE(q->port), &state);
    if (state.ddr & (q->qpi ? QPI_DATA_MASK : 0x02)) {
        q->errors++;
        fprintf(stderr, "qpi: the AVR drives a data line that the device drives\n");
    }

    if (q->qpi) {
        for (int i = 0; i < 4; i++) {
            avr_raise_irq(q->data_irq[i], (symbol >> i) & 1);
        }
    } else {
        avr_raise_irq(q->data_irq[1], symbol);
    }
}

static void qpi_hold_hook(avr_irq_t *irq, uint32_t value, void *param)
{
    qpi_t *q = (qpi_t *)param;
    int held = !(value & 1);

    if (held == q->held) {
        return;
    }
    q->held = held;
    if (q->selected && q->clk) {
        q->errors++;
        fprintf(stderr, "qpi: HOLD %s while SCK is high\n", held ? "low" : "high");
    }
    if (!held && q->selected && q->driving) {
        qpi_drive(q);
    }
}

static void qpi_clk_hook(avr_irq_t *irq, uint32_t value, void *param)
{
    qpi_t *q = (qpi_t *)param;
    int clk = value & 1;
    int rising = clk && !q->clk;
    int falling = !clk && q->clk;
    int bits = q->qpi ? 4 : 1;

    q->clk = clk;
    if (!q->selected || q->held) {
        return;
    }

    if (rising && q->wait_clocks > 0) {
        q->wait_clocks--;
    } else if (rising) {
        uint8_t symbol = q->data_irq[0]->value & 1;
        for (int i = 1; q->qpi && i < 4; i++) {
            symbol |= (uint8_t)((q->data_irq[i]->value & 1) << i);
        }
        q->in_byte = (uint8_t)((q->in_byte << bits) | symbol);
        q->in_bits += bits;
        if (q->in_bits == 8) {
            q->in_bits = 0;
            q->device.byte_in(q->device.param, q->in_byte);
        }
    } else if (falling && q->wait_clocks == 0) {
        if (q->out_bits == 0) {
            int byte = q->device.byte_out(q->device.param);
            q->driving = byte >= 0;
            if (!q->driving) {
                return;
            }
            q->out_byte = (uint8_t)byte;
            q->out_bits = 8;
        }
        q->out_bits -= bits;
        qpi_drive(q);
    }
}

void qpi_init(qpi_t *q, avr_t *avr, char port, int cs_pin, int hold_pin, qpi_device_t device)
{
    memset(q, 0, sizeof(*q));
    q->device = device;
    q->avr = avr;
    q->port = port;

    for (int i = 0; i < 4; i++) {
        q->data_irq[i] = avr_io_getirq(avr, AVR_IOCTL_IOPORT_GETIRQ(port), i);
    }
    avr_irq_register_notify(avr_io_getirq(avr, AVR_IOCTL_IOPORT_GETIRQ(port), QPI_CLK_PIN),
                            qpi_clk_hook, q);
    avr_irq_register_notify(avr_io_getirq(avr, AVR_IOCTL_IOPORT_GETIRQ(port), cs_pin), qpi_cs_hook,
                            q);
    if (hold_pin >= 0) {
        avr_irq_register_notify(avr_io_getirq(avr, AVR_IOCTL_IOPORT_GETIRQ(port), hold_pin),
                                qpi_hold_hook, q);
    }
}

void qpi_set_mode(qpi_t *q, int qpi) { q->qpi = qpi; }

void qpi_set_wait(qpi_t *q, int clocks) { q->wait_clocks = clocks; }
