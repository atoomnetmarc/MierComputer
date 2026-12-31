/**
 * @file screen.h
 * @brief Draws the game with terminal escape sequences.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef SCREEN_H
#define SCREEN_H

#include "shapes.h"

#define ESC "\033"

/* Styles. 1 - KINDS are the colors of shapes[]. */
#define PLAIN   0
#define BOLD    (KINDS + 1)
#define INVERSE (KINDS + 2)
#define TITLE   (KINDS + 3)

void text_at(int r, int c, int s, const char *text);
/* Draws a cell of the field. The color is PLAIN or the kind of the block + 1. */
void draw_cell(int r, int c, int color);
void draw_field(void);
void draw_numbers(int score, int lines);
void draw_next(int kind);
/* Clears the screen, and draws all parts that stay the same during the game. */
void draw_screen(void);

#endif /* SCREEN_H */
