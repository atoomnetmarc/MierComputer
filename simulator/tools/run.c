/**
 * @file run.c
 * @brief Runs a MierComputer EEPROM image on the interpreter in simavr, with
 * the UART on stdin and stdout.
 *
 * Usage: run <main.elf> <image.bin>
 *
 * main.elf is the interpreter firmware, image.bin the EEPROM image from
 * address 0x00800000. Input goes to the UART after the first pass through
 * `fetch`: during the power-up sequence, the interpreter receives no
 * bytes. The program stops when the MierComputer program writes HALT and
 * the firmware sleeps. On a terminal, echo and line
 * buffering are off, so that each key goes to the program at once, and the
 * simulation runs in real time, so that time-outs such as the 1.5 s of the
 * boot stage agree with the wall clock; Ctrl-C stops the program.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#include "platform.h"
#include "sim_avr.h"
#include "sim_elf.h"
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>

/* interpreter/platform/defs.inc and uart/uart.inc. */
#define FREQUENCY 12000000
#define BAUD      9600
/* Cycles between two polls of stdin: about 1 ms. */
#define POLL_CYCLES 12000

static struct termios saved;
static avr_logger_p simavr_logger;

/* The messages of simavr without its debug messages. */
static void load_logger(avr_t *avr, const int level, const char *format, va_list args)
{
    if (level != LOG_DEBUG) {
        simavr_logger(avr, level, format, args);
    }
}

static void restore_terminal(void) { tcsetattr(STDIN_FILENO, TCSANOW, &saved); }

static void raw_terminal(void)
{
    struct termios raw;

    if (tcgetattr(STDIN_FILENO, &saved) < 0) {
        return;
    }
    raw = saved;
    raw.c_lflag &= ~(tcflag_t)(ICANON | ECHO);
    tcsetattr(STDIN_FILENO, TCSANOW, &raw);
    atexit(restore_terminal);
}

/* Sleeps until the wall clock since start reaches the simulated time of cycle. */
static void wait_real_time(struct timespec start, avr_cycle_count_t cycle)
{
    uint64_t ns = cycle * 1000 / (FREQUENCY / 1000000);

    start.tv_sec += (time_t)(ns / 1000000000);
    start.tv_nsec += (long)(ns % 1000000000);
    if (start.tv_nsec >= 1000000000) {
        start.tv_sec++;
        start.tv_nsec -= 1000000000;
    }
    clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &start, NULL);
}

/* Moves at most one byte from stdin to the UART, when the UART has room. */
static void poll_stdin(uart_t *uart, int *open, int *pending)
{
    struct pollfd fd = {.fd = STDIN_FILENO, .events = POLLIN};
    unsigned char byte;

    if (*pending < 0 && *open && poll(&fd, 1, 0) > 0) {
        if (read(STDIN_FILENO, &byte, 1) == 1) {
            *pending = byte;
        } else {
            *open = 0;
        }
    }
    if (*pending >= 0 && uart_host_send(uart, (uint8_t)*pending) == 0) {
        *pending = -1;
    }
}

int main(int argc, char **argv)
{
    elf_firmware_t elf = {0};
    platform_t platform;
    struct timespec start;
    struct stat image;
    avr_t *avr;
    avr_cycle_count_t next_poll = 0;
    uint32_t fetch = 0;
    uint32_t code_size;
    int running = 0;
    int real_time = isatty(STDIN_FILENO);
    int state = cpu_Running;
    int open = 1;
    int pending = -1;
    int byte;

    if (argc != 3) {
        fprintf(stderr, "usage: %s <main.elf> <image.bin>\n", argv[0]);
        return 2;
    }
    avr = avr_make_mcu_by_name("at90s1200");
    if (!avr || elf_read_firmware(argv[1], &elf) < 0) {
        fprintf(stderr, "cannot load %s on the at90s1200 core\n", argv[1]);
        return 1;
    }
    avr->frequency = FREQUENCY;
    avr_init(avr);
    /* The interpreter is one chunk of flash. avr_load_firmware frees it. */
    code_size = elf.chunks->size;
    simavr_logger = avr_global_logger_get();
    avr_global_logger_set(load_logger);
    avr_load_firmware(avr, &elf);
    avr_global_logger_set(simavr_logger);
    for (uint32_t i = 0; i < elf.symbolcount; i++) {
        if (!strcmp(elf.symbol[i]->symbol, "fetch")) {
            fetch = elf.symbol[i]->addr;
        }
    }
    if (platform_init(&platform, avr, BAUD) < 0 ||
        eeprom_load_image(&platform.eeprom, argv[2]) < 0 || stat(argv[2], &image) < 0) {
        fprintf(stderr, "cannot load %s\n", argv[2]);
        return 1;
    }
    fprintf(stderr, "MierComputer interpreter: %u of %u bytes of AT90S1200 flash\n", code_size,
            avr->flashend + 1);
    fprintf(stderr, "MierComputer program: %lld bytes of EEPROM (%s)\n", (long long)image.st_size,
            argv[2]);
    if (real_time) {
        raw_terminal();
    }
    clock_gettime(CLOCK_MONOTONIC, &start);
    while (state != cpu_Done && state != cpu_Crashed) {
        state = avr_run(avr);
        running |= avr->pc == fetch;
        if (running && avr->cycle >= next_poll) {
            next_poll = avr->cycle + POLL_CYCLES;
            poll_stdin(&platform.uart, &open, &pending);
            if (real_time) {
                wait_real_time(start, avr->cycle);
            }
        }
        while ((byte = uart_host_recv(&platform.uart)) >= 0) {
            putchar(byte);
            fflush(stdout);
        }
    }
    platform_release(&platform);
    avr_terminate(avr);
    free(avr);
    return state == cpu_Done ? 0 : 1;
}
