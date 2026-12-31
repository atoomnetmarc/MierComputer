/**
 * @file command.h
 * @brief Line input and hex parsing of the loader and the monitor.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef COMMAND_H
#define COMMAND_H

#define LINE_SIZE 64

/* Returns the value of a hex digit, or -1. */
int hex_digit(int c);
/* Reads a hex number after spaces at *p. Returns 0 without digits. */
int parse(const char **p, unsigned *value);
/* Reads a line that starts with c, with echo and backspace. */
void read_line(char *line, int c);

#endif /* COMMAND_H */
