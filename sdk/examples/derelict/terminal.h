/**
 * @file terminal.h
 * @brief The terminals of the ship computer.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef TERMINAL_H
#define TERMINAL_H

/* Reads an item of the crew that no terminal read before. If there is none, shows the text of the
   terminal in the cell: a tip that no other terminal gives, or a mail when there is no such tip. A
   terminal keeps its text. When the player followed the tip, it shows the next crew log. */
void use_terminal(int pos, int cell, unsigned char *things);

#endif /* TERMINAL_H */
