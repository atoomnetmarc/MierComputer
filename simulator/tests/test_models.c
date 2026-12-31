/**
 * @file test_models.c
 * @brief Host-side functional tests for the AT90S1200 platform models.
 *
 * Each test runs on a new AVR and platform. The test writes the PORT and
 * DDR registers through the simavr I/O callbacks, as an `out` instruction
 * does, and reads the PIN registers. After each test the models must
 * report exactly the expected number of errors.
 *
 * I/O addresses: datasheet 0838H, page 10, Table 1 "The AT90S1200 I/O
 * Space".
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#include "avr_ioport.h"
#include "platform.h"
#include "sim_avr.h"
#include "sim_cycle_timers.h"
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#define DDRB  0x17
#define PORTD 0x12
#define DDRD  0x11

#define SCK       (1u << QPI_CLK_PIN)
#define SRAM_CS   (1u << SRAM_CS_PIN)
#define EEPROM_CS (1u << EEPROM_CS_PIN)
#define IDLE      (SRAM_CS | EEPROM_CS)
#define RX        (1u << UART_RX_PIN)
#define TX        (1u << UART_TX_PIN)

#define FREQUENCY 12000000
#define BAUD      19200
#define TWC       (6000 * (FREQUENCY / 1000000))

static int failures = 0;
static const char *current_test;

#define CHECK(condition, message)                                     \
    do {                                                              \
        if (!(condition)) {                                           \
            fprintf(stderr, "FAIL: %s: %s\n", current_test, message); \
            failures++;                                               \
        }                                                             \
    } while (0)

typedef struct fixture_t {
    avr_t *avr;
    platform_t platform;
    int expected_errors;
} fixture_t;

/* The chip select of one memory on the shared bus, and its bus mode. */
typedef struct bus_t {
    uint8_t cs;
    int qpi;
} bus_t;

static const bus_t sram_spi = {SRAM_CS, 0};
static const bus_t sram_sqi = {SRAM_CS, 1};
static const bus_t eeprom = {EEPROM_CS, 0};

/* ---- Pin access ---- */

static void io_write(avr_t *avr, uint8_t io, uint8_t value)
{
    avr->io[io].w.c(avr, AVR_IO_TO_DATA(io), value, avr->io[io].w.param);
}

static uint8_t pin_read(avr_t *avr, char name)
{
    avr_ioport_state_t state;
    avr_ioctl(avr, AVR_IOCTL_IOPORT_GETSTATE(name), &state);
    return state.pin;
}

static void advance(avr_t *avr, avr_cycle_count_t cycles)
{
    for (avr_cycle_count_t i = 0; i < cycles; i++) {
        avr->cycle++;
        avr_cycle_timer_process(avr);
    }
}

/* ---- Memory bus ---- */

/* PORTD with the chip select of bus low, SCK low and the data symbol. */
static uint8_t port(const bus_t *bus, uint8_t symbol) { return (IDLE & ~bus->cs) | symbol; }

static void begin(avr_t *avr, const bus_t *bus)
{
    io_write(avr, PORTD, IDLE);
    io_write(avr, DDRD, QPI_DATA_MASK | SCK | IDLE);
    io_write(avr, PORTD, port(bus, 0));
}

static void end(avr_t *avr) { io_write(avr, PORTD, IDLE); }

/* Data changes while SCK is low; the device samples on the rising edge. */
static void send(avr_t *avr, const bus_t *bus, uint8_t byte)
{
    int bits = bus->qpi ? 4 : 1;

    for (int shift = 8 - bits; shift >= 0; shift -= bits) {
        uint8_t symbol = (byte >> shift) & ((1u << bits) - 1);
        io_write(avr, PORTD, port(bus, symbol));
        io_write(avr, PORTD, port(bus, symbol) | SCK);
    }
}

static void wait(avr_t *avr, const bus_t *bus, int clocks)
{
    for (int i = 0; i < clocks; i++) {
        io_write(avr, PORTD, port(bus, 0));
        io_write(avr, PORTD, port(bus, 0) | SCK);
    }
}

/* The device drives data on the falling edge; SPI data is on SIO1 (SO). */
static uint8_t receive(avr_t *avr, const bus_t *bus)
{
    int bits = bus->qpi ? 4 : 1;
    uint8_t byte = 0;

    io_write(avr, DDRD, SCK | IDLE | (bus->qpi ? 0 : 0x01));
    for (int i = 0; i < 8; i += bits) {
        io_write(avr, PORTD, port(bus, 0));
        uint8_t pin = pin_read(avr, MEMORY_PORT);
        byte = (uint8_t)((byte << bits) | (bus->qpi ? (pin & QPI_DATA_MASK) : ((pin >> 1) & 1)));
        io_write(avr, PORTD, port(bus, 0) | SCK);
    }
    io_write(avr, PORTD, port(bus, 0));
    return byte;
}

static void command(avr_t *avr, const bus_t *bus, uint8_t instruction)
{
    begin(avr, bus);
    send(avr, bus, instruction);
    end(avr);
}

/* Sends instruction and a 24-bit address, but no CS high. */
static void begin_address(avr_t *avr, const bus_t *bus, uint8_t instruction, uint32_t address)
{
    begin(avr, bus);
    send(avr, bus, instruction);
    send(avr, bus, (uint8_t)(address >> 16));
    send(avr, bus, (uint8_t)(address >> 8));
    send(avr, bus, (uint8_t)address);
}

static void write_bytes(avr_t *avr, const bus_t *bus, uint32_t address, const uint8_t *data,
                        int count)
{
    begin_address(avr, bus, 0x02, address);
    for (int i = 0; i < count; i++) {
        send(avr, bus, data[i]);
    }
    end(avr);
}

/* READ 03h with the dummy clocks of the bus mode; reads one byte. */
static uint8_t read_byte(avr_t *avr, const bus_t *bus, uint32_t address)
{
    begin_address(avr, bus, 0x03, address);
    wait(avr, bus, bus->qpi ? 2 : 0);
    uint8_t byte = receive(avr, bus);
    end(avr);
    return byte;
}

/* Returns the status register, or -1 when two reads in one CS period differ. */
static int read_status(avr_t *avr)
{
    begin(avr, &eeprom);
    send(avr, &eeprom, 0x05);
    uint8_t first = receive(avr, &eeprom);
    uint8_t second = receive(avr, &eeprom);
    end(avr);
    return (first == second) ? first : -1;
}

/* Polls WIP every 100 us. */
static void wait_ready(avr_t *avr)
{
    while (read_status(avr) & 0x01) {
        advance(avr, 100 * (FREQUENCY / 1000000));
    }
}

static void eeprom_write(avr_t *avr, uint32_t address, const uint8_t *data, int count)
{
    command(avr, &eeprom, 0x06);
    write_bytes(avr, &eeprom, address, data, count);
    wait_ready(avr);
}

/* ---- SRAM ---- */

static void test_sram_eqio(fixture_t *t)
{
    command(t->avr, &sram_spi, 0x38);
    CHECK(sram_in_sqi_mode(&t->platform.sram), "38h enters SQI mode");
}

static void test_sram_eqio_in_sqi(fixture_t *t)
{
    command(t->avr, &sram_spi, 0x38);
    command(t->avr, &sram_sqi, 0x38);
    CHECK(sram_in_sqi_mode(&t->platform.sram), "38h is unsupported in SQI mode");
    t->expected_errors = 1;
}

static void test_sram_rstio(fixture_t *t)
{
    command(t->avr, &sram_spi, 0xFF);
    CHECK(!sram_in_sqi_mode(&t->platform.sram), "FFh in SPI mode keeps SPI mode");
    command(t->avr, &sram_spi, 0x38);
    command(t->avr, &sram_sqi, 0xFF);
    CHECK(!sram_in_sqi_mode(&t->platform.sram), "SQI FFh returns to SPI mode");
}

static void test_sram_unsupported(fixture_t *t)
{
    command(t->avr, &sram_spi, 0x05);
    t->expected_errors = 1;
}

static void test_sram_spi_write_read(fixture_t *t)
{
    const uint8_t data[2] = {0xAA, 0xBB};

    write_bytes(t->avr, &sram_spi, 0x01FFFF, data, 2);
    CHECK(sram_get_byte(&t->platform.sram, 0x01FFFF) == 0xAA, "02h writes byte 0");
    CHECK(sram_get_byte(&t->platform.sram, 0x000000) == 0xBB, "02h rolls over to 00000h");
    CHECK(read_byte(t->avr, &sram_spi, 0x01FFFF) == 0xAA, "03h, no dummy byte");
    CHECK(read_byte(t->avr, &sram_spi, 0xFE0000) == 0xBB, "address bits 23-17 are don't care");
}

static void test_sram_sqi_write_read(fixture_t *t)
{
    const uint8_t data[2] = {0x5A, 0xC3};

    command(t->avr, &sram_spi, 0x38);
    write_bytes(t->avr, &sram_sqi, 0x012345, data, 2);
    CHECK(sram_get_byte(&t->platform.sram, 0x012345) == 0x5A, "SQI 02h writes byte 0");
    CHECK(sram_get_byte(&t->platform.sram, 0x012346) == 0xC3, "SQI 02h writes byte 1");
    CHECK(read_byte(t->avr, &sram_sqi, 0x012346) == 0xC3, "SQI 03h, one dummy byte");
}

/* ---- EEPROM ---- */

static void test_eeprom_wren(fixture_t *t)
{
    CHECK(read_status(t->avr) == 0x00, "status after power-up");
    begin(t->avr, &eeprom);
    send(t->avr, &eeprom, 0x06);
    wait(t->avr, &eeprom, 1);
    end(t->avr);
    CHECK(read_status(t->avr) == 0x00, "06h with 9 bits is ignored");
    command(t->avr, &eeprom, 0x06);
    CHECK(read_status(t->avr) == 0x02, "06h sets WEL");
}

static void test_eeprom_read(fixture_t *t)
{
    eeprom_set_byte(&t->platform.eeprom, 0x01FFFF, 0x5A);
    eeprom_set_byte(&t->platform.eeprom, 0x000000, 0xC3);
    CHECK(read_byte(t->avr, &eeprom, 0x01FFFF) == 0x5A, "03h reads the byte");
    CHECK(read_byte(t->avr, &eeprom, 0x800000) == 0xC3, "address bits 23-17 are don't care");

    begin_address(t->avr, &eeprom, 0x03, 0x01FFFF);
    int last = receive(t->avr, &eeprom);
    int first = receive(t->avr, &eeprom);
    CHECK(last == 0x5A && first == 0xC3, "03h rolls over to 00000h");
    end(t->avr);
}

static void test_eeprom_write(fixture_t *t)
{
    const uint8_t data[3] = {0xA5, 0x0F, 0x3C};
    const eeprom_t *e = &t->platform.eeprom;

    write_bytes(t->avr, &eeprom, 0x000100, data, 1);
    CHECK(eeprom_get_byte(e, 0x000100) == 0xFF, "02h without WEL is ignored");

    command(t->avr, &eeprom, 0x06);
    write_bytes(t->avr, &eeprom, 0x000100, data, 0);
    CHECK(read_status(t->avr) == 0x02, "02h without data is ignored");

    eeprom_write(t->avr, 0x000100, data, 2);
    CHECK(eeprom_get_byte(e, 0x000100) == 0xA5 && eeprom_get_byte(e, 0x000101) == 0x0F,
          "02h writes the data bytes");
    CHECK(eeprom_get_byte(e, 0x000102) == 0xFF, "02h keeps the next byte");
    CHECK(read_status(t->avr) == 0x00, "02h clears WEL");

    eeprom_write(t->avr, 0x000100, &data[2], 1);
    CHECK(eeprom_get_byte(e, 0x000100) == 0x3C, "02h replaces the byte");

    eeprom_write(t->avr, 0x0001FE, data, 3);
    CHECK(eeprom_get_byte(e, 0x0001FE) == 0xA5 && eeprom_get_byte(e, 0x0001FF) == 0x0F &&
              eeprom_get_byte(e, 0x000200) == 0xFF,
          "02h stays in the page");
    CHECK(eeprom_get_byte(e, 0x000100) == 0x3C, "02h wraps to the start of the page");

    command(t->avr, &eeprom, 0x06);
    begin_address(t->avr, &eeprom, 0x02, 0x000300);
    for (int i = 0; i < 257; i++) {
        send(t->avr, &eeprom, (uint8_t)(i == 256 ? 0x5A : 0xF0));
    }
    end(t->avr);
    wait_ready(t->avr);
    CHECK(eeprom_get_byte(e, 0x000300) == 0x5A && eeprom_get_byte(e, 0x000301) == 0xF0,
          "byte 257 overwrites byte 1");

    command(t->avr, &eeprom, 0x06);
    begin_address(t->avr, &eeprom, 0x02, 0x000400);
    send(t->avr, &eeprom, 0x00);
    wait(t->avr, &eeprom, 1);
    end(t->avr);
    CHECK(eeprom_get_byte(e, 0x000400) == 0xFF, "02h with 9 data bits is ignored");
}

static void test_eeprom_wip(fixture_t *t)
{
    const uint8_t data[1] = {0x00};
    const eeprom_t *e = &t->platform.eeprom;

    command(t->avr, &eeprom, 0x06);
    write_bytes(t->avr, &eeprom, 0x000000, data, 1);
    CHECK(read_status(t->avr) == 0x01, "WIP after 02h");
    command(t->avr, &eeprom, 0x06);
    CHECK(read_status(t->avr) == 0x01, "06h during WIP is ignored");
    eeprom_set_byte(&t->platform.eeprom, 0x000001, 0x11);
    begin_address(t->avr, &eeprom, 0x03, 0x000001);
    CHECK(receive(t->avr, &eeprom) != 0x11, "03h during WIP is ignored");
    end(t->avr);
    advance(t->avr, TWC - 200);
    CHECK(read_status(t->avr) == 0x01, "WIP before TWC");
    advance(t->avr, 200);
    CHECK(read_status(t->avr) == 0x00, "WIP 0 after TWC");
    CHECK(eeprom_get_byte(e, 0x000000) == 0x00, "02h wrote the byte");
    t->expected_errors = 2;
}

static void test_eeprom_unsupported(fixture_t *t)
{
    command(t->avr, &eeprom, 0x04);
    t->expected_errors = 1;
}

/* SRAM CS is EEPROM HOLD: an SRAM access pauses an EEPROM read. */
static void test_eeprom_hold(fixture_t *t)
{
    eeprom_set_byte(&t->platform.eeprom, 0x000010, 0x5A);
    eeprom_set_byte(&t->platform.eeprom, 0x000011, 0xC3);
    begin_address(t->avr, &eeprom, 0x03, 0x000010);
    uint8_t first = receive(t->avr, &eeprom);

    /* RSTIO FFh to the SRAM in SPI mode, with SIO0 - SIO3 high. */
    io_write(t->avr, PORTD, 0);
    io_write(t->avr, DDRD, QPI_DATA_MASK | SCK | IDLE);
    for (int i = 0; i < 8; i++) {
        io_write(t->avr, PORTD, QPI_DATA_MASK);
        io_write(t->avr, PORTD, QPI_DATA_MASK | SCK);
    }
    io_write(t->avr, PORTD, 0);
    io_write(t->avr, DDRD, SCK | IDLE | 0x01); /* SO input before HOLD high */
    io_write(t->avr, PORTD, SRAM_CS);
    uint8_t second = receive(t->avr, &eeprom);
    end(t->avr);
    CHECK(first == 0x5A && second == 0xC3, "the read continues after HOLD");
    CHECK(read_status(t->avr) == 0x00, "the EEPROM ignores the clocks during HOLD");

    /* HOLD low and high while SCK is high. */
    begin(t->avr, &eeprom);
    io_write(t->avr, PORTD, SRAM_CS | SCK);
    io_write(t->avr, PORTD, SCK);
    io_write(t->avr, PORTD, SRAM_CS | SCK);
    end(t->avr);
    t->expected_errors = 2;
}

/* ---- UART ---- */

/* Open drain: DDRB bit 7 = 1 drives TX low, 0 releases it. Bit 0 goes first. */
static void tx_frame(avr_t *avr, avr_cycle_count_t bit, uint16_t frame)
{
    for (int i = 0; i < 10; i++) {
        io_write(avr, DDRB, ((frame >> i) & 1) ? 0 : TX);
        advance(avr, bit);
    }
}

static uint16_t frame_8n1(uint8_t byte) { return (uint16_t)((byte << 1) | 0x200); }

static int rx_level(avr_t *avr) { return (pin_read(avr, UART_PORT) & RX) != 0; }

/* Returns the number of cycles until the falling edge of a start bit. */
static avr_cycle_count_t rx_start(avr_t *avr, avr_cycle_count_t limit)
{
    for (avr_cycle_count_t i = 0; i < limit; i++) {
        if (!rx_level(avr)) {
            return i;
        }
        advance(avr, 1);
    }
    return limit;
}

/* Samples a frame at the bit centres; returns the byte, or -1 on a framing error. */
static int rx_frame(avr_t *avr, avr_cycle_count_t bit)
{
    int byte = 0;

    advance(avr, bit / 2);
    if (rx_level(avr)) {
        return -1;
    }
    for (int i = 0; i < 8; i++) {
        advance(avr, bit);
        byte |= rx_level(avr) << i;
    }
    advance(avr, bit);
    return rx_level(avr) ? byte : -1;
}

static void test_uart_tx(fixture_t *t)
{
    avr_cycle_count_t bit = t->platform.uart.bit_cycles;

    tx_frame(t->avr, bit, frame_8n1(0x41));
    tx_frame(t->avr, bit, frame_8n1(0xFF));
    CHECK(uart_host_recv(&t->platform.uart) == 0x41, "decodes 41h");
    CHECK(uart_host_recv(&t->platform.uart) == 0xFF, "decodes FFh after release");
}

static void test_uart_tx_framing_error(fixture_t *t)
{
    avr_cycle_count_t bit = t->platform.uart.bit_cycles;

    tx_frame(t->avr, bit, frame_8n1(0x41) & 0x1FF);
    io_write(t->avr, DDRB, 0);
    advance(t->avr, bit);
    CHECK(uart_host_recv(&t->platform.uart) == -1, "drops a frame without stop bit");
    t->expected_errors = 1;
}

static void test_uart_rx(fixture_t *t)
{
    avr_cycle_count_t bit = t->platform.uart.bit_cycles;

    CHECK(rx_level(t->avr), "idles high");
    uart_host_send(&t->platform.uart, 0x41);
    uart_host_send(&t->platform.uart, 0xC5);
    CHECK(rx_start(t->avr, 2000) < 2000, "start bit");
    CHECK(rx_frame(t->avr, bit) == 0x41, "frame 41h");
    CHECK(rx_start(t->avr, 2 * bit) >= bit / 2, "stop bit lasts a full bit");
    CHECK(rx_frame(t->avr, bit) == 0xC5, "frame C5h");
}

static void test_uart_pty(fixture_t *t)
{
    avr_cycle_count_t bit = t->platform.uart.bit_cycles;
    char name[64];
    uint8_t byte = 0x5A;

    CHECK(uart_open_pty(&t->platform.uart, name, sizeof(name)) == 0, "opens a PTY");
    int terminal = open(name, O_RDWR | O_NOCTTY);
    CHECK(terminal >= 0, "opens the PTY slave");
    if (terminal < 0) {
        return;
    }

    CHECK(write(terminal, &byte, 1) == 1, "terminal writes");
    CHECK(rx_start(t->avr, 2000) < 2000, "start bit from the terminal");
    CHECK(rx_frame(t->avr, bit) == 0x5A, "frame from the terminal");

    tx_frame(t->avr, bit, frame_8n1(0xA5));
    advance(t->avr, 2000);
    byte = 0;
    CHECK(read(terminal, &byte, 1) == 1 && byte == 0xA5, "frame to the terminal");
    close(terminal);
}

/* ---- Runner ---- */

static const struct {
    const char *name;
    void (*run)(fixture_t *t);
} tests[] = {
    {"sram_eqio", test_sram_eqio},
    {"sram_eqio_in_sqi", test_sram_eqio_in_sqi},
    {"sram_rstio", test_sram_rstio},
    {"sram_unsupported", test_sram_unsupported},
    {"sram_spi_write_read", test_sram_spi_write_read},
    {"sram_sqi_write_read", test_sram_sqi_write_read},
    {"eeprom_wren", test_eeprom_wren},
    {"eeprom_read", test_eeprom_read},
    {"eeprom_write", test_eeprom_write},
    {"eeprom_wip", test_eeprom_wip},
    {"eeprom_unsupported", test_eeprom_unsupported},
    {"eeprom_hold", test_eeprom_hold},
    {"uart_tx", test_uart_tx},
    {"uart_tx_framing_error", test_uart_tx_framing_error},
    {"uart_rx", test_uart_rx},
    {"uart_pty", test_uart_pty},
};

static int run_test(int index)
{
    fixture_t t = {0};

    current_test = tests[index].name;
    t.avr = avr_make_mcu_by_name("at90s1200");
    if (!t.avr) {
        CHECK(0, "no at90s1200 core");
        return -1;
    }
    t.avr->frequency = FREQUENCY;
    avr_init(t.avr);
    if (platform_init(&t.platform, t.avr, BAUD) < 0) {
        CHECK(0, "platform_init fails");
        return -1;
    }

    tests[index].run(&t);

    int errors = t.platform.sram.errors + t.platform.sram.bus.errors + t.platform.eeprom.errors +
                 t.platform.eeprom.bus.errors + t.platform.uart.errors;
    CHECK(errors == t.expected_errors, "unexpected number of model errors");
    platform_release(&t.platform);
    avr_terminate(t.avr);
    free(t.avr);
    return 0;
}

int main(void)
{
    int count = (int)(sizeof(tests) / sizeof(tests[0]));

    for (int i = 0; i < count && run_test(i) == 0; i++) {
    }
    if (failures) {
        fprintf(stderr, "%d failure(s)\n", failures);
        return 1;
    }
    printf("OK: %d tests\n", count);
    return 0;
}
