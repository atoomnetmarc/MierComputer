/**
 * @file demo.c
 * @brief The AT90S1200 platform for the browser: the interpreter firmware in
 * simavr with the memory and UART models of ../../simulator.
 *
 * The page writes the firmware to demo_flash() and the EEPROM image to
 * demo_eeprom(), after demo_init(). Then it calls demo_run() for each part of
 * the simulated time.
 *
 * FETCH is the address of the label `fetch` of the interpreter, which the
 * firmware reaches after the power-up sequence.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#include "avr_ioport.h"
#include "platform.h"
#include "sim_avr.h"
#include <emscripten.h>

/* interpreter/platform/defs.inc and uart/uart.inc. */
#define FREQUENCY 12000000
#define BAUD      9600
/* Cycles that simavr runs at most between two checks of its state. It stops earlier for a timer. */
#define RUN_CYCLES 1000

/* The LEDs of the board. Each LED is on while its line is low. */
enum { LED_STATUS, LED_RX, LED_TX, LEDS };

typedef struct {
    int on;
    avr_cycle_count_t since;
    uint32_t cycles; /* on, since the last demo_led_cycles() */
} led_t;

static avr_t *avr;
static platform_t platform;
static led_t leds[LEDS];
static int running;
static avr_cycle_count_t run_until;

static void led_set(int index, int on)
{
    led_t *led = &leds[index];

    if (led->on) {
        led->cycles += (uint32_t)(avr->cycle - led->since);
    }
    led->since = avr->cycle;
    led->on = on;
}

/* The firmware drives the LED and TX as open drain: DDRB = 1 makes the line low. */
static void direction_hook(avr_irq_t *irq, uint32_t value, void *param)
{
    led_set(LED_STATUS, (value >> LED_PIN) & 1);
    led_set(LED_TX, (value >> UART_TX_PIN) & 1);
}

static void rx_hook(avr_irq_t *irq, uint32_t value, void *param) { led_set(LED_RX, !(value & 1)); }

EMSCRIPTEN_KEEPALIVE int demo_init(void)
{
    avr = avr_make_mcu_by_name("at90s1200");
    if (!avr) {
        return -1;
    }
    avr->frequency = FREQUENCY;
    avr_init(avr);
    if (platform_init(&platform, avr, BAUD) < 0) {
        return -1;
    }
    avr_irq_register_notify(
        avr_io_getirq(avr, AVR_IOCTL_IOPORT_GETIRQ(LED_PORT), IOPORT_IRQ_DIRECTION_ALL),
        direction_hook, NULL);
    avr_irq_register_notify(platform.uart.rx_irq, rx_hook, NULL);
    return 0;
}

EMSCRIPTEN_KEEPALIVE uint8_t *demo_flash(void) { return avr->flash; }

EMSCRIPTEN_KEEPALIVE uint8_t *demo_eeprom(void) { return platform.eeprom.mem; }

/* Runs the AVR for a number of cycles. Returns 0 when the AVR stops: after HALT or a crash. */
EMSCRIPTEN_KEEPALIVE int demo_run(uint32_t cycles)
{
    run_until += cycles;
    while (avr->cycle < run_until) {
        int state = avr_run(avr);

        if (state == cpu_Done || state == cpu_Crashed) {
            return 0;
        }
        if (!running && avr->pc == FETCH) {
            running = 1;
            avr->run_cycle_limit = RUN_CYCLES;
        }
    }
    return 1;
}

/* Sends a byte to the UART. Returns 0 when it is not possible yet: during the power-up sequence the
   interpreter receives no bytes. */
EMSCRIPTEN_KEEPALIVE int demo_send(uint8_t byte)
{
    return running && uart_host_send(&platform.uart, byte) == 0;
}

/* Returns the next byte from the UART, or -1. */
EMSCRIPTEN_KEEPALIVE int demo_receive(void) { return uart_host_recv(&platform.uart); }

/* Returns the cycles that an LED was on since the last call. */
EMSCRIPTEN_KEEPALIVE uint32_t demo_led_cycles(int index)
{
    led_set(index, leds[index].on);
    uint32_t cycles = leds[index].cycles;

    leds[index].cycles = 0;
    return cycles;
}
