/**
 * @file test_firmware.c
 * @brief Runs firmware on the AT90S1200 platform models.
 *
 * The memory test firmware (tests/memory_test.S) runs the power-up
 * sequence of interpreter/memory/power_up.inc and then the memory routines.
 * A bus log records each chip select low period of each memory: start and
 * end cycle, and SIO0 - SIO3 at each rising clock edge. The EEPROM log
 * ignores the clock while SRAM CS (EEPROM HOLD) is low. The tests check
 * the commands in the log, the registers and the model state.
 *
 * The interpreter (interpreter/main.S) runs the MierComputer program
 * tests/instructions.s from the EEPROM. The tests check the results that
 * the program stores in the SRAM, GPIO and the LED. It also runs
 * tests/uart.s, with this test as the host on the other end of the UART.
 * The programs tests/blinky.s, tests/hello.s and tests/echo.s run with the
 * same host; the test checks the LED changes and the bytes on the UART.
 * In each run of the interpreter, the longest time between two RX tests is
 * at most a quarter bit (interpreter/uart/uart.inc).
 * The flasher (flasher/flasher.S) receives Intel HEX records from this test
 * as the host; the test checks the replies and the EEPROM.
 * tests/raw_eeprom.s writes the EEPROM through EEPROM_CS and EEPROM_DATA;
 * the test checks the EEPROM, the WIP polls and the bytes the program
 * reads back.
 * tests/ldq_eeprom.s runs ldq from the EEPROM while this test sends bytes.
 * Each further triple of arguments is a TinyCC test image (tests/tcc_*.c),
 * its expected output and its cycle limit: the interpreter runs the image,
 * and the test compares its UART bytes with the output of the same program
 * from the host compiler.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#include "avr_ioport.h"
#include "platform.h"
#include "sim_avr.h"
#include "sim_elf.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define FREQUENCY           12000000
#define BAUD                9600
#define TICK_CYCLES         156
#define BIT_CYCLES          1250
#define QUARTER_BIT_CYCLES  (BIT_CYCLES / 4)
#define MAX_CYCLES          40000000
#define MAX_TRANSFERS       32
#define MAX_SAMPLES         64
#define SRAM_WRITTEN        0x012345
#define SRAM_PRELOADED      0x004321
#define EEPROM_RESTART      0x012345
#define WRITE_CYCLE_END     1000
#define INSTRUCTION_RESULTS 0x000100
#define UART_RESULTS        0x001000
#define HOST_BYTES          257
#define MAX_HOST_RX         4096
#define BLINKY_INTERVAL     (FREQUENCY / 2)
#define RAW_RESULTS         0x000100
#define RAW_PAGE            0x010100
#define LDQ_RESULTS         0x000100
/* sbis PINB, RX and sbic PINB, RX: the RX tests of the interpreter. PINB
 * is I/O address 0x16 (0838H, page 10, "I/O Memory"). */
#define SBIS_RX (0x9BB0 | UART_RX_PIN)
#define SBIC_RX (0x99B0 | UART_RX_PIN)

static int failures = 0;
static const char *current_test;

#define CHECK(condition, message)                                     \
    do {                                                              \
        if (!(condition)) {                                           \
            fprintf(stderr, "FAIL: %s: %s\n", current_test, message); \
            failures++;                                               \
        }                                                             \
    } while (0)

/* ---- Bus log ---- */

typedef struct transfer_t {
    avr_cycle_count_t start;
    avr_cycle_count_t end;
    int samples;
    uint8_t nibble[MAX_SAMPLES];
} transfer_t;

typedef struct bus_log_t {
    avr_t *avr;
    int hold; /* the log ignores the clock while SRAM CS is low */
    int selected;
    int clk;
    int count;
    transfer_t transfer[MAX_TRANSFERS];
} bus_log_t;

static void log_cs_hook(avr_irq_t *irq, uint32_t value, void *param)
{
    bus_log_t *log = (bus_log_t *)param;
    int selected = !(value & 1);

    if (selected == log->selected || (selected && log->count == MAX_TRANSFERS)) {
        return;
    }
    log->selected = selected;
    if (selected) {
        transfer_t *t = &log->transfer[log->count++];
        memset(t, 0, sizeof(*t));
        t->start = log->avr->cycle;
    } else {
        log->transfer[log->count - 1].end = log->avr->cycle;
    }
}

static void log_clk_hook(avr_irq_t *irq, uint32_t value, void *param)
{
    bus_log_t *log = (bus_log_t *)param;
    int rising = (value & 1) && !log->clk;
    avr_ioport_state_t state;

    log->clk = value & 1;
    if (!rising || !log->selected) {
        return;
    }
    /* The pin levels as a PIN read gives them: PIN in the state is stale for outputs. */
    avr_ioctl(log->avr, AVR_IOCTL_IOPORT_GETSTATE(MEMORY_PORT), &state);
    uint8_t pins = (state.port & state.ddr) | (state.pin & ~state.ddr);
    if (log->hold && !(pins & (1 << SRAM_CS_PIN))) {
        return;
    }
    transfer_t *t = &log->transfer[log->count - 1];
    if (t->samples < MAX_SAMPLES) {
        t->nibble[t->samples++] = pins & QPI_DATA_MASK;
    }
}

static void log_init(bus_log_t *log, avr_t *avr, int cs_pin, int hold)
{
    memset(log, 0, sizeof(*log));
    log->avr = avr;
    log->hold = hold;
    avr_irq_register_notify(avr_io_getirq(avr, AVR_IOCTL_IOPORT_GETIRQ(MEMORY_PORT), cs_pin),
                            log_cs_hook, log);
    avr_irq_register_notify(avr_io_getirq(avr, AVR_IOCTL_IOPORT_GETIRQ(MEMORY_PORT), QPI_CLK_PIN),
                            log_clk_hook, log);
}

/* Byte `index` of a transfer in SPI form (SIO0) or SQI form, or -1. */
static int transfer_byte(const transfer_t *t, int sqi, int index)
{
    int per_byte = sqi ? 2 : 8;
    int first = index * per_byte;
    int byte = 0;

    if (first + per_byte > t->samples) {
        return -1;
    }
    for (int i = first; i < first + per_byte; i++) {
        byte = sqi ? (byte << 4) | t->nibble[i] : (byte << 1) | (t->nibble[i] & 1);
    }
    return byte;
}

/* An expected transfer: the form, the number of clocks, and the first bytes. */
typedef struct expect_t {
    int sqi;
    int clocks;
    int count;
    uint8_t bytes[5];
} expect_t;

/*
 * Compares the transfers from `first` with `expect`. In SPI form the SRAM
 * needs SIO2 and SIO3 (HOLD) high (23LC1024 DS20005142E, page 13, 3.6
 * "Hold Function").
 */
static void check_log(const bus_log_t *log, int first, const expect_t *expect, int count,
                      const char *name)
{
    char message[96];

    snprintf(message, sizeof(message), "%s: %d transfers, expected %d", name, log->count,
             first + count);
    CHECK(log->count == first + count, message);
    for (int i = 0; i < count && first + i < log->count; i++) {
        const transfer_t *t = &log->transfer[first + i];
        for (int b = 0; b < expect[i].count; b++) {
            snprintf(message, sizeof(message), "%s transfer %d byte %d", name, first + i, b);
            CHECK(transfer_byte(t, expect[i].sqi, b) == expect[i].bytes[b], message);
        }
        snprintf(message, sizeof(message), "%s transfer %d: %d clocks", name, first + i,
                 t->samples);
        CHECK(t->samples == expect[i].clocks, message);
        for (int s = 0; !log->hold && !expect[i].sqi && s < t->samples; s++) {
            snprintf(message, sizeof(message), "%s transfer %d: SIO2 or SIO3 low in SPI form", name,
                     first + i);
            CHECK((t->nibble[s] & 0x0C) == 0x0C, message);
        }
    }
}

/* The number of RDSR transfers at the start of the log. */
static int wip_polls(const bus_log_t *log)
{
    int n = 0;

    while (n < log->count && transfer_byte(&log->transfer[n], 0, 0) == 0x05) {
        n++;
    }
    return n;
}

/* ---- Fixture ---- */

typedef struct fixture_t {
    avr_t *avr;
    platform_t platform;
    bus_log_t sram_log;
    bus_log_t eeprom_log;
    int led;
    int led_changes;
    avr_cycle_count_t led_change;
    avr_cycle_count_t led_interval_min;
    int host_sent;
    const uint8_t *host_bytes;
    int host_count;
    avr_cycle_count_t host_wait_send;
    int host_rx_count;
    uint8_t host_rx[MAX_HOST_RX];
    avr_cycle_count_t host_rx_cycle[MAX_HOST_RX];
    const struct step_t *steps;
    int step_count;
    int step;
    int step_rx;
    const char *expect; /* the output of all steps */
    int expect_count;
    int checked;
    int stop;
    avr_cycle_count_t tx_rise;
    avr_cycle_count_t tx_rise_min;
    avr_cycle_count_t tx_fall;
    avr_cycle_count_t tx_deviation;
    uint32_t fetch;
    uint32_t record;
    uint32_t rx_tick;
    char (*lines)[64];
    int line_count;
    avr_cycle_count_t rx_cycle;
    avr_cycle_count_t rx_gap;
    uint32_t rx_gap_end;
    uint32_t rx_gap_pc;
    avr_cycle_count_t max_cycles;
} fixture_t;

static void led_hook(avr_irq_t *irq, uint32_t value, void *param)
{
    fixture_t *t = (fixture_t *)param;
    int led = (value >> LED_PIN) & 1;

    if (led != t->led) {
        avr_cycle_count_t interval = t->avr->cycle - t->led_change;

        if (t->led_changes && (!t->led_interval_min || interval < t->led_interval_min)) {
            t->led_interval_min = interval;
        }
        t->led = led;
        t->led_changes++;
        t->led_change = t->avr->cycle;
    }
}

static void clear_logs(fixture_t *t)
{
    t->sram_log.count = 0;
    t->eeprom_log.count = 0;
}

static int fixture_init(fixture_t *t, const char *firmware)
{
    elf_firmware_t elf;

    memset(t, 0, sizeof(*t));
    t->max_cycles = MAX_CYCLES;
    memset(&elf, 0, sizeof(elf));
    t->avr = avr_make_mcu_by_name("at90s1200");
    if (elf_read_firmware(firmware, &elf) < 0 || !t->avr) {
        fprintf(stderr, "FAIL: cannot load %s on the at90s1200 core\n", firmware);
        return -1;
    }
    t->avr->frequency = FREQUENCY;
    avr_init(t->avr);
    avr_load_firmware(t->avr, &elf);
    for (uint32_t i = 0; i < elf.symbolcount; i++) {
        if (!strcmp(elf.symbol[i]->symbol, "fetch")) {
            t->fetch = elf.symbol[i]->addr;
        }
        if (!strcmp(elf.symbol[i]->symbol, "record")) {
            t->record = elf.symbol[i]->addr;
        }
        if (!strcmp(elf.symbol[i]->symbol, "uart_rx_tick")) {
            t->rx_tick = elf.symbol[i]->addr;
        }
    }
    if (platform_init(&t->platform, t->avr, BAUD) < 0) {
        return -1;
    }
    log_init(&t->sram_log, t->avr, SRAM_CS_PIN, 0);
    log_init(&t->eeprom_log, t->avr, EEPROM_CS_PIN, 1);
    avr_irq_register_notify(
        avr_io_getirq(t->avr, AVR_IOCTL_IOPORT_GETIRQ(LED_PORT), IOPORT_IRQ_DIRECTION_ALL),
        led_hook, t);
    return 0;
}

static void fixture_release(fixture_t *t)
{
    platform_release(&t->platform);
    avr_terminate(t->avr);
    free(t->avr);
}

/*
 * The interpreter tests RX for a start bit with sbis or sbic PINB, RX, and
 * each tick of the UART tick loop handles RX at uart_rx_tick. Records the
 * longest time between two of these, the AVR address at its end, and the
 * MierComputer pc in r21 - r23.
 */
static void measure_rx(fixture_t *t)
{
    const avr_t *avr = t->avr;
    uint16_t opcode = avr->flash[avr->pc] | avr->flash[avr->pc + 1] << 8;

    if (avr->pc != t->rx_tick && opcode != SBIS_RX && opcode != SBIC_RX) {
        return;
    }
    if (t->rx_cycle && avr->cycle - t->rx_cycle > t->rx_gap) {
        t->rx_gap = avr->cycle - t->rx_cycle;
        t->rx_gap_end = avr->pc;
        t->rx_gap_pc = avr->data[21] | avr->data[22] << 8 | (uint32_t)avr->data[23] << 16;
    }
    t->rx_cycle = avr->cycle;
}

/*
 * Runs the firmware from reset until it sleeps, with `host` after each
 * step. For the interpreter, it checks the time between two RX tests.
 */
static void run(fixture_t *t, void (*host)(fixture_t *))
{
    avr_cycle_count_t start = t->avr->cycle;
    int state = cpu_Running;

    while (!t->stop && state != cpu_Done && state != cpu_Crashed &&
           t->avr->cycle - start < t->max_cycles) {
        state = avr_run(t->avr);
        if (t->rx_tick) {
            measure_rx(t);
        }
        if (host) {
            host(t);
        }
    }
    CHECK(t->stop || state == cpu_Done, "firmware does not reach sleep");
    if (t->rx_tick) {
        printf("%s: longest time between RX tests %llu cycles, to AVR %04X at pc %06X\n",
               current_test, (unsigned long long)t->rx_gap, t->rx_gap_end, t->rx_gap_pc);
        CHECK(t->rx_gap <= QUARTER_BIT_CYCLES, "time between RX tests exceeds a quarter bit");
    }
}

/* ---- Checks ---- */

/* The model errors, bus errors included. */
static void check_access(fixture_t *t)
{
    const platform_t *p = &t->platform;

    CHECK(p->uart.errors == 0 && p->sram.errors == 0 && p->sram.bus.errors == 0 &&
              p->eeprom.errors == 0 && p->eeprom.bus.errors == 0,
          "model errors");
}

static void check_results(fixture_t *t)
{
    const uint8_t *r = t->avr->data;

    CHECK(r[0] == 0x10 && r[1] == 0x11, "EEPROM stream at the reset vector");
    CHECK(r[2] == 0xA5 && sram_get_byte(&t->platform.sram, SRAM_WRITTEN) == 0xA5,
          "SRAM write and read");
    CHECK(r[3] == 0x3C, "SRAM read");
    CHECK(r[4] == 0x12, "EEPROM stream after SRAM accesses");
    CHECK(r[5] == 0x20 && r[6] == 0x21, "EEPROM stream restart");
    CHECK(sram_in_sqi_mode(&t->platform.sram), "SRAM in SQI mode");
    check_access(t);
}

/* The SRAM ignores address bits 23-17; bits 23-20 repeat the instruction. */
static const expect_t sram_expect[] = {
    {1, 2, 1, {0xFF}},                          /* RSTIO, SQI form */
    {0, 8, 1, {0x38}},                          /* EQIO, SPI form */
    {1, 10, 5, {0x02, 0x21, 0x23, 0x45, 0xA5}}, /* write */
    {1, 11, 4, {0x03, 0x31, 0x23, 0x45}},       /* read back */
    {1, 11, 4, {0x03, 0x30, 0x43, 0x21}},       /* read */
};

static const expect_t eeprom_expect[] = {
    {0, 16, 1, {0x05}},                   /* RDSR: WIP 0 */
    {0, 56, 4, {0x03, 0x80, 0x00, 0x00}}, /* stream at the reset vector, 3 bytes */
    {0, 48, 4, {0x03, 0x81, 0x23, 0x45}}, /* stream restart, 2 bytes */
};

#define COUNT(array) ((int)(sizeof(array) / sizeof((array)[0])))

/* ---- Tests ---- */

/*
 * Power-up, then a warm reset during an EEPROM write cycle: the power-up
 * sequence polls WIP until the write cycle ends.
 */
static void test_power_up(fixture_t *t)
{
    current_test = "power_up";
    for (uint32_t i = 0; i < 3; i++) {
        eeprom_set_byte(&t->platform.eeprom, i, (uint8_t)(0x10 + i));
        eeprom_set_byte(&t->platform.eeprom, EEPROM_RESTART + i, (uint8_t)(0x20 + i));
    }
    sram_set_byte(&t->platform.sram, SRAM_PRELOADED, 0x3C);
    run(t, NULL);
    check_log(&t->sram_log, 0, sram_expect, COUNT(sram_expect), "SRAM");
    CHECK(wip_polls(&t->eeprom_log) == 1, "one WIP poll");
    check_log(&t->eeprom_log, 0, eeprom_expect, COUNT(eeprom_expect), "EEPROM");
    check_results(t);

    /* The SRAM stays in SQI mode and the EEPROM read stream open. */
    current_test = "warm_reset";
    memset(t->avr->data, 0, 32);
    avr_reset(t->avr);
    /* avr_reset clears PINB; the UART model drives RX high. */
    avr_raise_irq(t->platform.uart.rx_irq, 1);
    clear_logs(t);
    t->platform.eeprom.busy_until = WRITE_CYCLE_END;
    run(t, NULL);
    int polls = wip_polls(&t->eeprom_log);
    printf("%s: %d WIP polls\n", current_test, polls);
    CHECK(polls > 1, "WIP polls");
    check_log(&t->sram_log, 0, sram_expect, COUNT(sram_expect), "SRAM");
    check_log(&t->eeprom_log, polls - 1, eeprom_expect, COUNT(eeprom_expect), "EEPROM");
    check_results(t);
}

/* Register and C of each `result` in tests/instructions.s, in order. */
static const uint8_t instruction_results[][2] = {
    {0x5A, 1}, /* ldi keeps C */
    {0x5A, 0}, /* mov keeps C */
    {0x10, 1}, /* add F0h + 20h */
    {0x31, 0}, /* adc 10h + 20h + 1 */
    {0x3F, 0}, /* or keeps C */
    {0x30, 1}, /* xor keeps C */
    {0x40, 1}, /* ror 81h with C = 0 */
    {0x81, 0}, /* ror 02h with C = 1 */
    {0xF0, 1}, /* com 0Fh */
    {0xFF, 1}, /* neg 01h */
    {0x00, 0}, /* neg 00h */
    {0x02, 1}, /* brcc, C = 1: not taken */
    {0x03, 0}, /* brcc, C = 0: taken */
    {0x05, 1}, /* brcs, C = 1: taken */
    {0x08, 0}, /* brcs, C = 0: not taken */
    {0x09, 0}, /* br */
    {0xA7, 0}, /* st and ld SRAM */
    {0xC3, 0}, /* ld EEPROM */
    {0xC3, 0}, /* st EEPROM has no effect */
    {0x55, 0}, /* st EEPROM keeps the SRAM */
    {0x77, 0}, /* jalr to SRAM and back, C of the copy loop */
    {0x0A, 0}, /* link quad 0x0000020A, byte 0 */
    {0x02, 0}, /* byte 1 */
    {0x00, 0}, /* byte 2 */
    {0x00, 0}, /* byte 3 */
    {0x1F, 0}, /* GPIO: outputs 1, inputs with pull-up */
    {0x0A, 0}, /* GPIO: outputs 0, inputs with pull-up */
    {0x00, 1}, /* lea keeps C, byte 0 */
    {0xAC, 0}, /* byte 1: carry from byte 0 */
    {0xFF, 0}, /* lea -1 with qd = qs, byte 1 */
    {0x00, 0}, /* byte 2: borrow */
    {0x22, 1}, /* stq keeps C and qd */
    {0xA1, 0}, /* ldq, byte 0 */
    {0xB2, 0}, /* byte 1 */
    {0xC3, 0}, /* byte 2 */
    {0xD4, 0}, /* byte 3 */
    {0xA1, 1}, /* ldq with qd = qs keeps C, byte 0 */
    {0xD4, 0}, /* byte 3 */
    {0x40, 0}, /* stq with qd = qs, byte 0 */
    {0x03, 0}, /* byte 1 */
    {0xC3, 1}, /* ldq from the EEPROM keeps C, byte 0 */
    {0x96, 0}, /* byte 1 */
    {0x3C, 0}, /* byte 2 */
    {0x69, 0}, /* byte 3 */
    {0x40, 1}, /* stq to the EEPROM keeps C */
    {0x00, 0}, /* and the SRAM */
};

/* The interpreter runs tests/instructions.s from the reset vector. */
static void test_interpreter(fixture_t *t, const char *image)
{
    char message[96];
    avr_ioport_state_t gpio;

    current_test = "interpreter";
    CHECK(t->rx_tick, "symbol uart_rx_tick");
    CHECK(eeprom_load_image(&t->platform.eeprom, image) == 0, "EEPROM image");
    run(t, NULL);
    for (int i = 0; i < COUNT(instruction_results); i++) {
        uint32_t address = INSTRUCTION_RESULTS + 2 * (uint32_t)i;
        int value = sram_get_byte(&t->platform.sram, address);
        int carry = sram_get_byte(&t->platform.sram, address + 1);
        snprintf(message, sizeof(message), "result %d: %02X C %d, expected %02X C %d", i, value,
                 carry, instruction_results[i][0], instruction_results[i][1]);
        CHECK(value == instruction_results[i][0] && carry == instruction_results[i][1], message);
    }
    avr_ioctl(t->avr, AVR_IOCTL_IOPORT_GETSTATE(LED_PORT), &gpio);
    CHECK(gpio.port == 0x0A && (gpio.ddr & 0x1F) == 0x15, "GPIO and GPIO_DIR in PORTB and DDRB");
    /* On at power-up, off and on by LED, off by HALT. */
    CHECK(t->led_changes == 4 && !t->led, "LED");
    check_access(t);
}

/* Receives one byte from the UART and records it, or returns -1. */
static int host_recv(fixture_t *t)
{
    int byte = uart_host_recv(&t->platform.uart);

    if (byte >= 0 && t->host_rx_count < MAX_HOST_RX) {
        t->host_rx_cycle[t->host_rx_count] = t->avr->cycle;
        t->host_rx[t->host_rx_count++] = (uint8_t)byte;
    }
    return byte;
}

static const uint8_t duplex_bytes[] = {0x11, 0x22, 0x33, 0x44};
#define WAIT_BYTE 0x5A

/*
 * The host of tests/uart.s: after 'S' it sends the bytes 00h - FFh and
 * EEh, after 'D' the duplex bytes, and 10 bits after 'E' WAIT_BYTE, when
 * the program waits in UART_RX.
 */
static void uart_host(fixture_t *t)
{
    uart_t *u = &t->platform.uart;
    int byte;

    while ((byte = host_recv(t)) >= 0) {
        if (byte == 'S') {
            t->host_sent = 0;
        }
        for (int i = 0; byte == 'D' && i < COUNT(duplex_bytes); i++) {
            uart_host_send(u, duplex_bytes[i]);
        }
        if (byte == 'E') {
            t->host_wait_send = t->avr->cycle + 10 * BIT_CYCLES;
        }
    }
    if (t->host_wait_send && t->avr->cycle >= t->host_wait_send) {
        uart_host_send(u, WAIT_BYTE);
        t->host_wait_send = 0;
    }
    while (t->host_sent >= 0 && t->host_sent < HOST_BYTES &&
           uart_host_send(u, t->host_sent < 256 ? (uint8_t)t->host_sent : 0xEE) == 0) {
        t->host_sent++;
    }
}

static void tx_hook(avr_irq_t *irq, uint32_t value, void *param)
{
    fixture_t *t = (fixture_t *)param;

    avr_cycle_count_t interval = t->avr->cycle - t->tx_rise;

    if (!(value & 1)) {
        return;
    }
    if (t->tx_rise && (!t->tx_rise_min || interval < t->tx_rise_min)) {
        t->tx_rise_min = interval;
    }
    t->tx_rise = t->avr->cycle;
}

/*
 * The interpreter runs tests/uart.s from the reset vector. The host UART
 * runs with a bit of `host_bit_cycles`.
 */
static void test_uart(fixture_t *t, const char *image, const char *name, uint32_t host_bit_cycles)
{
    const sram_t *sram = &t->platform.sram;
    char message[96];

    current_test = name;
    t->platform.uart.bit_cycles = host_bit_cycles;
    t->host_sent = -1;
    avr_irq_register_notify(avr_io_getirq(t->avr, AVR_IOCTL_IOPORT_GETIRQ(UART_PORT), UART_TX_PIN),
                            tx_hook, t);
    CHECK(eeprom_load_image(&t->platform.eeprom, image) == 0, "EEPROM image");
    run(t, uart_host);

    CHECK(t->host_rx_count == 19 && t->host_rx[0] == 'S' && t->host_rx[1] == 'D' &&
              t->host_rx[18] == 'E',
          "TX sync bytes");
    for (int i = 0; i < 16; i++) {
        snprintf(message, sizeof(message), "TX byte %d", i);
        CHECK(t->host_rx[2 + i] == (uint8_t)(0xF8 + i), message);
    }
    /*
     * Byte 05h has the shortest interval between rising TX edges: 2 bits.
     * The tick loop polls TOV0 every 4 cycles, so an edge is up to 3 cycles
     * late.
     */
    snprintf(message, sizeof(message), "TX rising edges %llu cycles apart",
             (unsigned long long)t->tx_rise_min);
    CHECK(t->tx_rise_min + 3 >= 2 * 8 * TICK_CYCLES && t->tx_rise_min <= 2 * 8 * TICK_CYCLES + 3,
          message);

    CHECK(sram_get_byte(sram, UART_RESULTS) == 3, "UART_STATUS 3 after overrun");
    CHECK(sram_get_byte(sram, UART_RESULTS + 1) == 0, "first byte");
    CHECK(sram_get_byte(sram, UART_RESULTS + 2) == 1, "UART_RX clears the overrun");
    for (int i = 1; i < 256; i++) {
        int byte = sram_get_byte(sram, UART_RESULTS + 2 + (uint32_t)i);
        snprintf(message, sizeof(message), "ring buffer byte %d: %02X", i, byte);
        CHECK(byte == i, message);
    }
    CHECK(sram_get_byte(sram, UART_RESULTS + 258) == 0, "UART_STATUS 0 when empty");
    for (int i = 0; i < COUNT(duplex_bytes); i++) {
        snprintf(message, sizeof(message), "full duplex byte %d", i);
        CHECK(sram_get_byte(sram, UART_RESULTS + 259 + (uint32_t)i) == duplex_bytes[i], message);
    }
    CHECK(sram_get_byte(sram, UART_RESULTS + 263) == WAIT_BYTE, "UART_RX waits for a byte");
    check_access(t);
}

/*
 * A MierComputer program that ends with HALT: the bytes the host sends,
 * the bytes it expects, the LED changes from power-up to HALT, and the
 * shortest time between two LED changes.
 */
typedef struct program_t {
    const char *name;
    const uint8_t *send;
    int send_count;
    const uint8_t *expect;
    int expect_count;
    int led_changes;
    avr_cycle_count_t led_interval;
} program_t;

/* Records the received bytes, and sends `host_bytes` once the interpreter fetches. */
static void program_host(fixture_t *t)
{
    uart_t *u = &t->platform.uart;

    while (host_recv(t) >= 0) {
    }
    if (t->host_sent < 0 && t->avr->pc == t->fetch) {
        t->host_sent = 0;
    }
    while (t->host_sent >= 0 && t->host_sent < t->host_count &&
           uart_host_send(u, t->host_bytes[t->host_sent]) == 0) {
        t->host_sent++;
    }
}

/* The interpreter runs `image` from the reset vector until HALT. */
static void test_program(fixture_t *t, const char *image, const program_t *p)
{
    char message[96];

    current_test = p->name;
    t->host_sent = -1;
    t->host_bytes = p->send;
    t->host_count = p->send_count;
    CHECK(eeprom_load_image(&t->platform.eeprom, image) == 0, "EEPROM image");
    run(t, program_host);
    snprintf(message, sizeof(message), "%d bytes received, expected %d", t->host_rx_count,
             p->expect_count);
    CHECK(t->host_rx_count == p->expect_count, message);
    for (int i = 0; i < p->expect_count && i < t->host_rx_count; i++) {
        snprintf(message, sizeof(message), "byte %d: %02X, expected %02X", i, t->host_rx[i],
                 p->expect[i]);
        CHECK(t->host_rx[i] == p->expect[i], message);
    }
    snprintf(message, sizeof(message), "%d LED changes, expected %d", t->led_changes,
             p->led_changes);
    CHECK(t->led_changes == p->led_changes && !t->led, message);
    CHECK(t->avr->cycle - t->led_change <= QUARTER_BIT_CYCLES, "HALT switches the LED off");
    printf("%s: shortest LED interval %llu cycles\n", current_test,
           (unsigned long long)t->led_interval_min);
    CHECK(t->led_interval_min >= p->led_interval, "LED interval");
    check_access(t);
}

/* ---- Flasher ---- */

/* Writes an Intel HEX record with CR LF into `line`. */
static void hex_record(char *line, uint8_t type, uint16_t address, const uint8_t *data, int count)
{
    uint8_t sum = (uint8_t)(count + (address >> 8) + address + type);
    int n = sprintf(line, ":%02X%04X%02X", count, address, type);

    for (int i = 0; i < count; i++) {
        n += sprintf(line + n, "%02X", data[i]);
        sum += data[i];
    }
    sprintf(line + n, "%02X\r\n", (uint8_t)-sum);
}

/* Sends the next line when the flasher waits for a record and has replied to each line. */
static void flasher_host(fixture_t *t)
{
    while (host_recv(t) >= 0) {
    }
    if (t->host_sent < 0 && t->avr->pc == t->record) {
        t->host_sent = 0;
    }
    if (t->host_sent >= 0 && t->host_sent < t->line_count && t->host_rx_count == t->host_sent) {
        for (const char *c = t->lines[t->host_sent]; *c; c++) {
            uart_host_send(&t->platform.uart, (uint8_t)*c);
        }
        t->host_sent++;
    }
}

/*
 * Each rising TX edge is a whole number of bits after the start bit edge.
 * A falling edge after more than 10 bits high starts a frame.
 */
static void flasher_tx_hook(avr_irq_t *irq, uint32_t value, void *param)
{
    fixture_t *t = (fixture_t *)param;
    avr_cycle_count_t now = t->avr->cycle;

    if (!(value & 1)) {
        if (now - t->tx_rise > 10 * BIT_CYCLES) {
            t->tx_fall = now;
        }
        return;
    }
    t->tx_rise = now;
    avr_cycle_count_t offset = now - t->tx_fall;
    avr_cycle_count_t bits = (offset + BIT_CYCLES / 2) / BIT_CYCLES;
    avr_cycle_count_t deviation =
        offset > bits * BIT_CYCLES ? offset - bits * BIT_CYCLES : bits * BIT_CYCLES - offset;
    if (deviation > t->tx_deviation) {
        t->tx_deviation = deviation;
    }
}

/*
 * Records: extended address 0080h, so 0x00800000 is EEPROM 0x000000; data
 * at 0x000000; data across the page boundary at 0x000100; a record with a
 * wrong checksum; a record in lowercase; a type 05 record; extended address
 * FF00h, bits 31-24 select nothing, and data at 0x003001; data across
 * 64 KiB; end of file. The bytes next to the data stay 00h. The TX edges
 * are within 1% of 9 bits of the bit grid.
 */
static void test_flasher(fixture_t *t, const char *name, uint32_t host_bit_cycles)
{
    static const uint8_t ext_80[] = {0x00, 0x80}, ext_ff[] = {0xFF, 0x00};
    static const uint8_t across[] = {0x11, 0x22, 0x33, 0x44}, bad[] = {0x55, 0x66};
    static const uint8_t lower[] = {0xAB, 0xCD}, start[] = {0x00, 0x80, 0x00, 0x00};
    static const uint8_t first[] = {0x01}, single[] = {0x77}, across_64k[] = {0x88, 0x99};
    static char lines[10][64];
    static const struct {
        uint32_t address;
        uint8_t value;
    } expect[] = {{0x000000, 0x01}, {0x000001, 0x00}, {0x0000FD, 0x00}, {0x0000FE, 0x11},
                  {0x0000FF, 0x22}, {0x000100, 0x33}, {0x000101, 0x44}, {0x000102, 0x00},
                  {0x002103, 0x00}, {0x002104, 0xAB}, {0x002105, 0xCD}, {0x002106, 0x00},
                  {0x003000, 0x00}, {0x003001, 0x77}, {0x003002, 0x00}, {0x00FFFE, 0x00},
                  {0x00FFFF, 0x88}, {0x010000, 0x99}, {0x010001, 0x00}};
    const eeprom_t *eeprom = &t->platform.eeprom;
    char message[96];

    current_test = name;
    t->platform.uart.bit_cycles = host_bit_cycles;
    for (int i = 0; i < COUNT(expect); i++) {
        eeprom_set_byte(&t->platform.eeprom, expect[i].address, 0x00);
    }
    hex_record(lines[0], 0x04, 0x0000, ext_80, 2);
    hex_record(lines[1], 0x00, 0x0000, first, 1);
    hex_record(lines[2], 0x00, 0x00FE, across, 4);
    hex_record(lines[3], 0x00, 0x2104, bad, 2);
    lines[3][13] ^= 1; /* first checksum digit */
    hex_record(lines[4], 0x00, 0x2104, lower, 2);
    for (char *c = lines[4]; *c; c++) {
        *c = (char)tolower(*c);
    }
    hex_record(lines[5], 0x05, 0x0000, start, 4);
    hex_record(lines[6], 0x04, 0x0000, ext_ff, 2);
    hex_record(lines[7], 0x00, 0x3001, single, 1);
    hex_record(lines[8], 0x00, 0xFFFF, across_64k, 2);
    hex_record(lines[9], 0x01, 0x0000, NULL, 0);
    t->lines = lines;
    t->line_count = COUNT(lines);
    t->host_sent = -1;
    avr_irq_register_notify(avr_io_getirq(t->avr, AVR_IOCTL_IOPORT_GETIRQ(UART_PORT), UART_TX_PIN),
                            flasher_tx_hook, t);
    run(t, flasher_host);
    printf("%s: TX edges up to %llu cycles off the bit grid\n", current_test,
           (unsigned long long)t->tx_deviation);
    CHECK(t->tx_deviation <= 9 * BIT_CYCLES / 100, "TX bit time");

    snprintf(message, sizeof(message), "replies \"%.*s\", expected \"...!......\"",
             t->host_rx_count < 16 ? t->host_rx_count : 16, (const char *)t->host_rx);
    CHECK(t->host_rx_count == 10 && !memcmp(t->host_rx, "...!......", 10), message);
    for (int i = 0; i < COUNT(expect); i++) {
        uint8_t value = eeprom_get_byte(eeprom, expect[i].address);
        snprintf(message, sizeof(message), "EEPROM %06X: %02X, expected %02X", expect[i].address,
                 value, expect[i].value);
        CHECK(value == expect[i].value, message);
    }
    CHECK(!t->led, "LED off after end of file");
    check_access(t);
}

/* ---- Raw EEPROM access ---- */

/*
 * tests/raw_eeprom.s writes 3 bytes at RAW_PAGE and polls WIP, from SRAM,
 * then reads the bytes back from the EEPROM. Results: the poll count, the
 * 3 bytes and the next. The bytes before and after stay 00h. The program
 * ends with WREN and a deselect, then HALT.
 */
static void test_raw_eeprom(fixture_t *t, const char *image)
{
    static const struct {
        uint32_t address;
        uint8_t value;
    } expect[] = {{RAW_PAGE - 1, 0x00},
                  {RAW_PAGE, 0x12},
                  {RAW_PAGE + 1, 0x34},
                  {RAW_PAGE + 2, 0x56},
                  {RAW_PAGE + 3, 0x00}};
    static const uint8_t read_back[] = {0x12, 0x34, 0x56, 0x00};
    const eeprom_t *eeprom = &t->platform.eeprom;
    const sram_t *sram = &t->platform.sram;
    char message[96];

    current_test = "raw_eeprom";
    CHECK(eeprom_load_image(&t->platform.eeprom, image) == 0, "EEPROM image");
    for (int i = 0; i < COUNT(expect); i++) {
        eeprom_set_byte(&t->platform.eeprom, expect[i].address, 0x00);
    }
    run(t, NULL);
    for (int i = 0; i < COUNT(expect); i++) {
        uint8_t value = eeprom_get_byte(eeprom, expect[i].address);
        snprintf(message, sizeof(message), "EEPROM %06X: %02X, expected %02X", expect[i].address,
                 value, expect[i].value);
        CHECK(value == expect[i].value, message);
    }
    int polls = sram_get_byte(sram, RAW_RESULTS) | sram_get_byte(sram, RAW_RESULTS + 1) << 8;
    printf("%s: %d WIP polls after WRITE\n", current_test, polls);
    CHECK(polls > 1, "WIP polls");
    for (int i = 0; i < COUNT(read_back); i++) {
        int value = sram_get_byte(sram, RAW_RESULTS + 2 + (uint32_t)i);
        snprintf(message, sizeof(message), "read back %d: %02X, expected %02X", i, value,
                 read_back[i]);
        CHECK(value == read_back[i], message);
    }
    CHECK(eeprom->wel && !eeprom->bus.selected, "WREN and deselect before HALT");
    check_access(t);
}

/* ---- Boot stage, loader and monitor ---- */

#define BOOT_MESSAGE   "Press enter now to start the loader.\r\n"
#define COPY_MESSAGE   "Copying the loader to SRAM................\r\n"
#define LOADER_MESSAGE "MierComputer loader\r\n"
#define MONITOR_RAM    0x018000
#define LOADER_RAM     0x01C000
#define LOADER_IMAGE   0x001000
#define SLOT_IMAGE     0x004000

/* Sends `send`, then expects `expect` from the loader or the monitor. */
typedef struct step_t {
    const char *send;
    const char *expect;
} step_t;

/*
 * Sends the next step when the firmware has written the output of the steps
 * before. Stops the run at the first wrong byte.
 */
static void monitor_host(fixture_t *t)
{
    while (host_recv(t) >= 0) {
    }
    for (; t->checked < t->host_rx_count; t->checked++) {
        if (t->checked >= t->expect_count || t->host_rx[t->checked] != t->expect[t->checked]) {
            t->stop = 1;
            return;
        }
    }
    while (t->step < t->step_count && t->host_rx_count >= t->step_rx) {
        for (const char *c = t->steps[t->step].send; *c; c++) {
            CHECK(uart_host_send(&t->platform.uart, (uint8_t)*c) == 0, "host send");
        }
        t->step_rx += (int)strlen(t->steps[t->step].expect);
        t->step++;
    }
}

/* Runs `steps` with the host and compares the output of each step. */
static void run_steps(fixture_t *t, const step_t *steps, int count)
{
    static char expect[MAX_HOST_RX];
    char message[192];
    int offset = 0;

    t->expect_count = 0;
    for (int i = 0; i < count; i++) {
        int n = (int)strlen(steps[i].expect);
        CHECK(t->expect_count + n <= MAX_HOST_RX, "expected output fits");
        memcpy(expect + t->expect_count, steps[i].expect, (size_t)n);
        t->expect_count += n;
    }
    t->expect = expect;
    t->checked = 0;
    t->stop = 0;
    t->steps = steps;
    t->step_count = count;
    t->step = 0;
    t->step_rx = 0;
    t->host_rx_count = 0;
    run(t, monitor_host);
    for (int i = 0; i < count; i++) {
        int n = (int)strlen(steps[i].expect);
        int received = offset < t->host_rx_count ? t->host_rx_count - offset : 0;
        snprintf(message, sizeof(message), "step %d: \"%.*s\", expected \"%s\"", i,
                 received < n ? received : n, (const char *)t->host_rx + offset, steps[i].expect);
        CHECK(received >= n && !memcmp(t->host_rx + offset, steps[i].expect, (size_t)n), message);
        offset += n;
    }
    snprintf(message, sizeof(message), "%d bytes received, expected %d", t->host_rx_count, offset);
    CHECK(t->host_rx_count == offset, message);
}

/*
 * The image holds the boot stage, the loader and tests/tcc_hello.c in the
 * program slot. Without Enter, the boot stage starts the program after
 * 1 - 2 s.
 */
static void test_boot_timeout(fixture_t *t, const char *image, const char *monitor)
{
    static const step_t steps[] = {{"", BOOT_MESSAGE "Hello, world!\n"}};
    const int message = (int)strlen(BOOT_MESSAGE);

    current_test = "boot_timeout";
    CHECK(eeprom_load_image(&t->platform.eeprom, image) == 0, "EEPROM image");
    t->max_cycles = 3ULL * FREQUENCY;
    run_steps(t, steps, COUNT(steps));
    if (t->host_rx_count > message) {
        avr_cycle_count_t wait = t->host_rx_cycle[message] - t->host_rx_cycle[message - 1];
        printf("%s: %llu cycles from the message to the program\n", current_test,
               (unsigned long long)wait);
        CHECK(wait >= FREQUENCY && wait <= 2ULL * FREQUENCY, "wait of 1 - 2 s");
    }
    check_access(t);
}

/* Writes the Intel HEX record of the bytes, as they are, with CR LF into `line`. */
static void raw_record(char *line, const uint8_t *bytes, int count)
{
    uint8_t sum = 0;
    int n = sprintf(line, ":");

    for (int i = 0; i < count; i++) {
        n += sprintf(line + n, "%02X", bytes[i]);
        sum += bytes[i];
    }
    sprintf(line + n, "%02X\r\n", (uint8_t)-sum);
}

/*
 * Enter starts the loader. Intel HEX records: a program at 0x2000 in SRAM;
 * a wrong checksum; a record in the SRAM of the loader; extended address
 * FF00h, bits 31-24 select nothing; a wrong count, an odd number of digits
 * and a wrong character; end of file. An unknown command gives '?'. The
 * test puts the monitor into the SRAM, and `g` of the loader starts it.
 * Each command of the monitor, then `g` runs the program, which writes
 * HALT.
 */
static void test_monitor(fixture_t *t, const char *image, const char *monitor)
{
    static const uint8_t halt[] = {0x00, 0x01, 0x01, 0x00, 0x02, 0x00, 0x03, 0xFF, 0x30, 0x00};
    static const uint8_t ext_01[] = {0x00, 0x01}, ext_ff[] = {0xFF, 0x00}, ext_00[] = {0x00, 0x00};
    static const uint8_t one[] = {0x11}, ff[] = {0xFF},
                         wrong_count[] = {0x02, 0x30, 0x02, 0x00, 0x22};
    static char lines[11][64];
    static char show[1200];
    const step_t steps[] = {
        {"", BOOT_MESSAGE},
        {"\r", COPY_MESSAGE LOADER_MESSAGE},
        {"\r\n", ""},
        {lines[0], "."},
        {lines[1], "!"},
        {lines[2], "."},
        {lines[3], "!"},
        {lines[4], "."},
        {lines[5], "."},
        {lines[6], "."},
        {lines[7], "!"},
        {lines[8], "!"},
        {lines[9], "!"},
        {lines[10], "."},
        {"m\r", "m\r\n?\r\n"},
        {"g 18000\r", "g 18000\r\nMierComputer monitor, ? for help\r\n"},
        {"?\r", "?\r\n"
                "m a [b]     show a - b                    m 0 3f\r\n"
                "w a x...    write bytes x from a          w 100 12 34 56\r\n"
                "f a b x     fill a - b with x             f 0 ff 0\r\n"
                "t a b c     copy a - b to c               t 0 ff 1000\r\n"
                "h a b x...  hunt a - b for bytes x        h 0 ffff 12 34\r\n"
                "g a         go to a                       g 804000\r\n"},
        {"x\r", "x\r\n?\r\n"},
        {"m\r", "m\r\n?\r\n"},
        {"w 1000 01 02 03 aa\r", "w 1000 01 02 03 aa\r\n"},
        {"f 1004 1007 55\r", "f 1004 1007 55\r\n"},
        {"t 1000 1007 1002\r", "t 1000 1007 1002\r\n"},
        {"m 1000 1x\b00f\r", "m 1000 1x\b \b00f\r\n"
                             "00001000  01 02 01 02 03 AA 55 55 55 55 00 00 00 00 00 00\r\n"},
        {"t 1002 1005 1000\r", "t 1002 1005 1000\r\n"},
        {"t 1005 1000 2000\r", "t 1005 1000 2000\r\n?\r\n"},
        {"m 1000 1012\r", "m 1000 1012\r\n"
                          "00001000  01 02 03 AA 03 AA 55 55 55 55 00 00 00 00 00 00\r\n"
                          "00001010  00 00 00\r\n"},
        {"m 1000\r", show},
        {"h 1000 100f 55 55\r", "h 1000 100f 55 55\r\n00001006 00001007 00001008 \r\n"},
        {"h 1000 100f\r", "h 1000 100f\r\n?\r\n"},
        {"m 2000 2009\r", "m 2000 2009\r\n00002000  00 01 01 00 02 00 03 FF 30 00\r\n"},
        {"g 2000\r", "g 2000\r\n"},
    };
    int n =
        sprintf(show, "m 1000\r\n00001000  01 02 03 AA 03 AA 55 55 55 55 00 00 00 00 00 00\r\n");

    current_test = "monitor";
    for (int i = 1; i < 16; i++) {
        n += sprintf(show + n, "%08X  00 00 00 00 00 00 00 00 00 00 00 00 00 00 00 00\r\n",
                     0x1000 + 16 * i);
    }
    hex_record(lines[0], 0x00, 0x2000, halt, COUNT(halt));
    hex_record(lines[1], 0x00, 0x3000, one, 1);
    lines[1][11] ^= 1; /* first checksum digit */
    hex_record(lines[2], 0x04, 0x0000, ext_01, 2);
    hex_record(lines[3], 0x00, LOADER_RAM & 0xFFFF, one, 1);
    hex_record(lines[4], 0x04, 0x0000, ext_ff, 2);
    hex_record(lines[5], 0x00, 0x3001, one, 1);
    hex_record(lines[6], 0x04, 0x0000, ext_00, 2);
    raw_record(lines[7], wrong_count, COUNT(wrong_count));
    hex_record(lines[8], 0x00, 0x3003, one, 1);
    memmove(lines[8] + 14, lines[8] + 13, 3);
    lines[8][13] = '0'; /* an odd number of digits */
    hex_record(lines[9], 0x00, 0x3004, ff, 1);
    lines[9][10] = 'G'; /* "FF" to "FG" */
    hex_record(lines[10], 0x01, 0x0000, NULL, 0);
    CHECK(eeprom_load_image(&t->platform.eeprom, image) == 0, "EEPROM image");
    FILE *f = fopen(monitor, "rb");
    CHECK(f != NULL, "monitor image");
    if (f) {
        CHECK(fread(t->platform.sram.mem + MONITOR_RAM, 1, LOADER_RAM - MONITOR_RAM, f) > 0 &&
                  feof(f),
              "monitor image fits");
        fclose(f);
    }
    t->max_cycles = 70ULL * FREQUENCY;
    run_steps(t, steps, COUNT(steps));
    char message[32];
    for (uint32_t a = 0x3000; a <= 0x3004; a++) {
        snprintf(message, sizeof(message), "SRAM %06X", a);
        CHECK(sram_get_byte(&t->platform.sram, a) == (a == 0x3001 ? 0x11 : 0x00), message);
    }
    CHECK(sram_get_byte(&t->platform.sram, LOADER_RAM) ==
              eeprom_get_byte(&t->platform.eeprom, LOADER_IMAGE),
          "record in the SRAM of the loader");
    CHECK(!t->led, "HALT");
    check_access(t);
}

/*
 * Enter starts the loader. It receives the program in the slot of the
 * image again as Intel HEX, after the test fills the slot with 00h, and a
 * record over a page boundary. Records to the boot stage, into the loader
 * and past the EEPROM end get '!'.
 * image again as Intel HEX, after the test fills the slot with 00h, and a
 * record over a page boundary. Records to the boot stage and past the
 * EEPROM end get '!'. `g` runs the program. test_slot_boot gets the
 * EEPROM.
 */
static uint8_t slot_eeprom[EEPROM_SIZE];

static void test_slot_upload(fixture_t *t, const char *image, const char *monitor)
{
    enum { RECORDS = 4096 / 32 + 8, CHECKED = SLOT_IMAGE + 0x2000, END = EEPROM_SIZE - 0x10 };
    static const uint8_t ext_80[] = {0x00, 0x80}, ext_81[] = {0x00, 0x81};
    static char lines[RECORDS][80];
    static step_t steps[RECORDS + 8];
    static uint8_t expect[CHECKED], cross[32];
    char message[64];
    int size = 0x1000, n = 0, line = 0;

    current_test = "slot_upload";
    CHECK(eeprom_load_image(&t->platform.eeprom, image) == 0, "EEPROM image");
    while (size > 0 && eeprom_get_byte(&t->platform.eeprom, SLOT_IMAGE + size - 1) == 0xFF) {
        size--;
    }
    /* Expected: the image, the program, and 00h with the record over a page boundary. */
    for (uint32_t a = 0; a < CHECKED; a++) {
        expect[a] =
            a < SLOT_IMAGE + (uint32_t)size ? eeprom_get_byte(&t->platform.eeprom, a) : 0x00;
    }
    for (int i = 0; i < COUNT(cross); i++) {
        cross[i] = (uint8_t)(0xA0 + i);
        expect[SLOT_IMAGE + 0x10F0 + i] = cross[i];
    }
    for (uint32_t a = SLOT_IMAGE; a < CHECKED; a++) {
        eeprom_set_byte(&t->platform.eeprom, a, 0x00);
    }
    eeprom_set_byte(&t->platform.eeprom, END, 0x00);

    steps[n++] = (step_t){"", BOOT_MESSAGE};
    steps[n++] = (step_t){"\r", COPY_MESSAGE LOADER_MESSAGE};
    hex_record(lines[line], 0x04, 0x0000, ext_80, 2);
    steps[n++] = (step_t){lines[line++], "."};
    hex_record(lines[line], 0x00, 0x0000, cross, 1);
    steps[n++] = (step_t){lines[line++], "!"};
    hex_record(lines[line], 0x00, (SLOT_IMAGE - 1) & 0xFFFF, cross, 2);
    steps[n++] = (step_t){lines[line++], "!"};
    for (int i = 0; i < size; i += 32) {
        hex_record(lines[line], 0x00, (uint16_t)(SLOT_IMAGE + i), expect + SLOT_IMAGE + i,
                   size - i < 32 ? size - i : 32);
        steps[n++] = (step_t){lines[line++], "."};
    }
    hex_record(lines[line], 0x00, (SLOT_IMAGE + 0x10F0) & 0xFFFF, cross, COUNT(cross));
    steps[n++] = (step_t){lines[line++], "."};
    hex_record(lines[line], 0x04, 0x0000, ext_81, 2);
    steps[n++] = (step_t){lines[line++], "."};
    hex_record(lines[line], 0x00, END & 0xFFFF, cross, COUNT(cross));
    steps[n++] = (step_t){lines[line++], "!"};
    hex_record(lines[line], 0x01, 0x0000, NULL, 0);
    steps[n++] = (step_t){lines[line++], "."};
    steps[n++] = (step_t){"g 804000\r", "g 804000\r\nHello, world!\n"};
    t->max_cycles = 100ULL * FREQUENCY;
    run_steps(t, steps, n);
    for (uint32_t a = 0; a < CHECKED; a++) {
        uint8_t value = eeprom_get_byte(&t->platform.eeprom, a);
        if (value != expect[a]) {
            snprintf(message, sizeof(message), "EEPROM %06X: %02X, expected %02X", a, value,
                     expect[a]);
            CHECK(0, message);
            break;
        }
    }
    CHECK(eeprom_get_byte(&t->platform.eeprom, END) == 0x00, "EEPROM end");
    CHECK(!t->led, "HALT");
    check_access(t);
    memcpy(slot_eeprom, t->platform.eeprom.mem, EEPROM_SIZE);
}

/* After a power cycle with the EEPROM of test_slot_upload, the boot stage starts the program. */
static void test_slot_boot(fixture_t *t, const char *image, const char *monitor)
{
    static const step_t steps[] = {{"", BOOT_MESSAGE "Hello, world!\n"}};

    current_test = "slot_boot";
    memcpy(t->platform.eeprom.mem, slot_eeprom, EEPROM_SIZE);
    t->max_cycles = 3ULL * FREQUENCY;
    run_steps(t, steps, COUNT(steps));
    check_access(t);
}

/* Sends a byte after each frame and a pause that varies, so that the start
 * bits come at all points of the ldq. */
static void ldq_host(fixture_t *t)
{
    if (host_recv(t) >= 0) {
        t->host_sent = 0;
        t->host_wait_send = t->avr->cycle;
    }
    if (t->host_sent >= 0 && t->avr->cycle >= t->host_wait_send) {
        uart_host_send(&t->platform.uart, 0x55);
        t->host_sent++;
        t->host_wait_send = t->avr->cycle + 11 * BIT_CYCLES + (uint32_t)t->host_sent * 37 % 4000;
    }
}

/* tests/ldq_eeprom.s: 2 pointers in the EEPROM that point to each other. */
static void test_ldq_eeprom(fixture_t *t, const char *image)
{
    static const uint32_t chain[] = {0x00800FF1, 0x0081230E};
    uint32_t value = 0;

    current_test = "ldq_eeprom";
    t->host_sent = -1;
    CHECK(eeprom_load_image(&t->platform.eeprom, image) == 0, "EEPROM image");
    for (int i = 0; i < 8; i++) {
        eeprom_set_byte(&t->platform.eeprom, (chain[i / 4] & 0x1FFFF) + (uint32_t)i % 4,
                        (uint8_t)(chain[1 - i / 4] >> 8 * (i % 4)));
    }
    run(t, ldq_host);
    for (int i = 0; i < 4; i++) {
        value |= (uint32_t)sram_get_byte(&t->platform.sram, LDQ_RESULTS + (uint32_t)i) << 8 * i;
    }
    printf("%s: %d bytes during the ldq\n", current_test, t->host_sent);
    CHECK(t->host_sent > 100, "bytes during the ldq");
    CHECK(value == chain[0], "ldq after a start bit");
    check_access(t);
}

int main(int argc, char **argv)
{
    fixture_t t;

    if (argc != 11 && (argc < 13 || (argc - 13) % 3)) {
        fprintf(
            stderr,
            "usage: %s <memory_test.elf> <interpreter.elf> <instructions.bin> <uart.bin> "
            "<blinky.bin> <hello.bin> <echo.bin> <flasher.elf> <raw_eeprom.bin> <ldq_eeprom.bin> "
            "[<monitor_test.bin> <monitor.bin> [<tcc.bin> <tcc.out> <max_cycles>]...]\n",
            argv[0]);
        return 2;
    }
    current_test = "fixture";
    if (fixture_init(&t, argv[1]) < 0) {
        return 1;
    }
    test_power_up(&t);
    fixture_release(&t);
    if (fixture_init(&t, argv[2]) < 0) {
        return 1;
    }
    test_interpreter(&t, argv[3]);
    fixture_release(&t);
    /* The host baud rate 2% above and below 9600. */
    const struct {
        const char *name;
        uint32_t bit_cycles;
    } hosts[] = {{"uart_host_fast", BIT_CYCLES * 98 / 100},
                 {"uart_host_slow", BIT_CYCLES * 102 / 100}};
    for (int i = 0; i < COUNT(hosts); i++) {
        if (fixture_init(&t, argv[2]) < 0) {
            return 1;
        }
        test_uart(&t, argv[4], hosts[i].name, hosts[i].bit_cycles);
        fixture_release(&t);
    }
    /* Echo: the host sends 01h - FFh and 00h, and expects them back. */
    static const uint8_t hello[] = "Hello, world!\n";
    uint8_t echo[256];
    for (int i = 0; i < COUNT(echo); i++) {
        echo[i] = (uint8_t)(i + 1);
    }
    /*
     * LED: on at power-up, then Blinky toggles it 4 times, then off by HALT.
     * Blinky has a delay of about 0.5 s before each toggle and before HALT.
     */
    const program_t programs[] = {
        {"blinky", NULL, 0, NULL, 0, 6, BLINKY_INTERVAL},
        {"hello", NULL, 0, hello, COUNT(hello) - 1, 2, 0},
        {"echo", echo, COUNT(echo), echo, COUNT(echo), 2, 0},
    };
    for (int i = 0; i < COUNT(programs); i++) {
        if (fixture_init(&t, argv[2]) < 0) {
            return 1;
        }
        test_program(&t, argv[5 + i], &programs[i]);
        fixture_release(&t);
    }
    /* The flasher, with the host baud rate at 9600 and 2% above and below. */
    const struct {
        const char *name;
        uint32_t bit_cycles;
    } flasher_hosts[] = {{"flasher", BIT_CYCLES},
                         {"flasher_host_fast", BIT_CYCLES * 98 / 100},
                         {"flasher_host_slow", BIT_CYCLES * 102 / 100}};
    for (int i = 0; i < COUNT(flasher_hosts); i++) {
        if (fixture_init(&t, argv[8]) < 0) {
            return 1;
        }
        test_flasher(&t, flasher_hosts[i].name, flasher_hosts[i].bit_cycles);
        fixture_release(&t);
    }
    if (fixture_init(&t, argv[2]) < 0) {
        return 1;
    }
    test_raw_eeprom(&t, argv[9]);
    fixture_release(&t);
    if (fixture_init(&t, argv[2]) < 0) {
        return 1;
    }
    test_ldq_eeprom(&t, argv[10]);
    fixture_release(&t);
    /* The boot stage, the loader and the monitor, without and with Enter. */
    void (*monitor_tests[])(fixture_t *, const char *, const char *) = {
        test_boot_timeout, test_monitor, test_slot_upload, test_slot_boot};
    for (int i = 0; argc > 12 && i < COUNT(monitor_tests); i++) {
        if (fixture_init(&t, argv[2]) < 0) {
            return 1;
        }
        monitor_tests[i](&t, argv[11], argv[12]);
        fixture_release(&t);
    }
    /* Each TinyCC program: its EEPROM image, its expected UART output and its cycle limit. */
    for (int i = 13; i < argc; i += 3) {
        static uint8_t expect[MAX_HOST_RX];
        FILE *f = fopen(argv[i + 1], "rb");
        int count = 0;

        current_test = argv[i];
        CHECK(f != NULL, "expected output");
        if (f) {
            count = (int)fread(expect, 1, sizeof(expect), f);
            CHECK(feof(f), "expected output fits");
            fclose(f);
        }
        const program_t tcc = {argv[i], NULL, 0, expect, count, 2, 0};
        if (fixture_init(&t, argv[2]) < 0) {
            return 1;
        }
        /* Not zero, so that the zeros of _start are visible */
        memset(t.platform.sram.mem, 0xA5, SRAM_SIZE);
        t.max_cycles = strtoull(argv[i + 2], NULL, 0);
        test_program(&t, argv[i], &tcc);
        fixture_release(&t);
    }
    if (failures) {
        fprintf(stderr, "%d failure(s)\n", failures);
        return 1;
    }
    printf("OK: firmware tests\n");
    return 0;
}
