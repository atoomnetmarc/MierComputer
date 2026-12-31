/**
 * @file platform.h
 * @brief Wiring of the AT90S1200 platform models.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef PLATFORM_H
#define PLATFORM_H

#include "eeprom.h"
#include "sram.h"
#include "uart.h"

#ifdef __cplusplus
extern "C" {
#endif

/* interpreter/platform/defs.inc. */
#define MEMORY_PORT     'D'
#define SRAM_CS_PIN     5
#define EEPROM_CS_PIN   6
#define EEPROM_HOLD_PIN SRAM_CS_PIN
#define LED_PORT        'B'
#define LED_PIN         6

typedef struct platform_t {
    sram_t sram;
    eeprom_t eeprom;
    uart_t uart;
} platform_t;

int platform_init(platform_t *platform, avr_t *avr, int baud);
void platform_release(platform_t *platform);

#ifdef __cplusplus
};
#endif

#endif /* PLATFORM_H */
