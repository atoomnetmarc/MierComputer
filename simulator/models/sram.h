/**
 * @file sram.h
 * @brief Functional model of the 23LC1024 128 KiB SPI/SQI SRAM.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef SRAM_H
#define SRAM_H

#include "qpi.h"
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define SRAM_SIZE 0x20000

typedef enum { SRAM_COMMAND = 0, SRAM_ADDRESS, SRAM_READ, SRAM_WRITE, SRAM_IGNORE } sram_phase_t;

typedef struct sram_t {
    qpi_t bus;
    uint8_t *mem;
    sram_phase_t phase;
    uint8_t command;
    uint32_t address;
    int address_bytes;
    int errors; /* unsupported instructions */
} sram_t;

int sram_init(sram_t *s, avr_t *avr, char port, int cs_pin);
void sram_release(sram_t *s);
uint8_t sram_get_byte(const sram_t *s, uint32_t address);
void sram_set_byte(sram_t *s, uint32_t address, uint8_t value);
int sram_in_sqi_mode(const sram_t *s);

#ifdef __cplusplus
};
#endif

#endif /* SRAM_H */
