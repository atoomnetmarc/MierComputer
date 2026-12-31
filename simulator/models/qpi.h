/**
 * @file qpi.h
 * @brief Functional bit-banged SPI/SQI slave bus for simavr.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef QPI_H
#define QPI_H

#include "sim_avr.h"
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * The memories share one port: SIO0 - SIO3 on bits 0 - 3 and the clock
 * on bit 4. Each memory has its own active-low chip select
 * (interpreter/platform/defs.inc).
 */
#define QPI_DATA_MASK 0x0F
#define QPI_CLK_PIN   4

/*
 * A device receives every complete byte clocked in and supplies bytes
 * clocked out. byte_out returns -1 when the device does not drive the
 * data lines. select is called on each change of chip select, before
 * the bus clears a partial byte.
 */
typedef struct qpi_device_t {
    void (*select)(void *param, int selected);
    void (*byte_in)(void *param, uint8_t byte);
    int (*byte_out)(void *param);
    void *param;
} qpi_device_t;

typedef struct qpi_t {
    qpi_device_t device;
    avr_t *avr;
    char port;
    avr_irq_t *data_irq[4];
    int qpi; /* 0 = SPI, 1 = SQI */
    int selected;
    int held; /* the active-low HOLD input is low */
    int clk;
    uint8_t in_byte;
    int in_bits;
    uint8_t out_byte;
    int out_bits;
    int driving; /* the device drives the data lines */
    int wait_clocks;
    int errors; /* HOLD changes while SCK is high, bus contention */
} qpi_t;

void qpi_init(qpi_t *q, avr_t *avr, char port, int cs_pin, int hold_pin, qpi_device_t device);
void qpi_set_mode(qpi_t *q, int qpi);
void qpi_set_wait(qpi_t *q, int clocks);

#ifdef __cplusplus
};
#endif

#endif /* QPI_H */
