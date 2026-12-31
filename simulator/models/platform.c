/**
 * @file platform.c
 * @brief Wiring of the AT90S1200 platform models.
 *
 * Memory bus on port D: SIO0 - SIO3 on PD0 - PD3, SCK on PD4, SRAM CS on
 * PD5, EEPROM CS on PD6. The EEPROM has SI on SIO0 and SO on SIO1, and
 * its HOLD input is the SRAM CS line.
 * UART: RX on PB5, TX on PB7.
 *
 * External pull resistors: pull-ups on both CS lines and on TX. The
 * pull-ups on SIO2 and SIO3 are not modelled: a simavr pull resistor
 * overrides the value that the SRAM drives.
 *
 * The pinout and the pull resistors follow interpreter/platform/defs.inc.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#include "platform.h"
#include "avr_ioport.h"

#define BIT(pin) (1u << (pin))

/* Sets the pull resistors of a port and the power-up level of the pulled pins. */
static int platform_pull(avr_t *avr, avr_ioport_external_t pull)
{
    if (avr_ioctl(avr, AVR_IOCTL_IOPORT_SET_EXTERNAL(pull.name), &pull) < 0) {
        return -1;
    }
    for (int pin = 0; pin < 8; pin++) {
        if (pull.mask & BIT(pin)) {
            avr_raise_irq(avr_io_getirq(avr, AVR_IOCTL_IOPORT_GETIRQ(pull.name), pin),
                          (pull.value >> pin) & 1);
        }
    }
    return 0;
}

int platform_init(platform_t *platform, avr_t *avr, int baud)
{
    avr_ioport_external_t pull_b = {
        .name = UART_PORT,
        .mask = BIT(UART_TX_PIN),
        .value = BIT(UART_TX_PIN),
    };
    avr_ioport_external_t pull_d = {
        .name = MEMORY_PORT,
        .mask = BIT(SRAM_CS_PIN) | BIT(EEPROM_CS_PIN),
        .value = BIT(SRAM_CS_PIN) | BIT(EEPROM_CS_PIN),
    };

    if (platform_pull(avr, pull_b) < 0 || platform_pull(avr, pull_d) < 0) {
        return -1;
    }
    if (sram_init(&platform->sram, avr, MEMORY_PORT, SRAM_CS_PIN) < 0 ||
        eeprom_init(&platform->eeprom, avr, MEMORY_PORT, EEPROM_CS_PIN, EEPROM_HOLD_PIN) < 0) {
        sram_release(&platform->sram);
        return -1;
    }
    uart_init(&platform->uart, avr, baud);
    return 0;
}

void platform_release(platform_t *platform)
{
    uart_release(&platform->uart);
    eeprom_release(&platform->eeprom);
    sram_release(&platform->sram);
}
