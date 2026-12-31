/**
 * @file eeprom.h
 * @brief Functional model of the 25LC1024 128 KiB SPI EEPROM.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef EEPROM_H
#define EEPROM_H

#include "qpi.h"
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define EEPROM_SIZE 0x20000
#define EEPROM_PAGE 256

typedef enum {
    EEPROM_COMMAND = 0,
    EEPROM_ADDRESS,
    EEPROM_READ,
    EEPROM_STATUS,
    EEPROM_WRITE,
    EEPROM_IGNORE
} eeprom_phase_t;

typedef struct eeprom_t {
    qpi_t bus;
    avr_t *avr;
    avr_cycle_count_t busy_until; /* WIP is 1 before this cycle */
    uint8_t *mem;
    int wel;
    eeprom_phase_t phase;
    uint8_t command;
    uint32_t address;
    int bytes;                 /* bytes after the instruction in this CS low period */
    uint8_t page[EEPROM_PAGE]; /* WRITE data by address bits 7-0 */
    int errors;                /* unsupported instructions */
} eeprom_t;

int eeprom_init(eeprom_t *e, avr_t *avr, char port, int cs_pin, int hold_pin);
void eeprom_release(eeprom_t *e);
int eeprom_load_image(eeprom_t *e, const char *path);
void eeprom_set_byte(eeprom_t *e, uint32_t address, uint8_t value);
uint8_t eeprom_get_byte(const eeprom_t *e, uint32_t address);

#ifdef __cplusplus
};
#endif

#endif /* EEPROM_H */
