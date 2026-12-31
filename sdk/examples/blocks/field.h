/**
 * @file field.h
 * @brief The field and the falling block.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef FIELD_H
#define FIELD_H

#include "shapes.h"

#define ROWS 20
#define COLS 10

/* 0 for an empty cell, else the kind of the block + 1. Rows of 16, so that the index is a shift. */
extern unsigned char field[ROWS][16];

struct falling_t {
    int kind;
    int row; /* The row and column of its box. */
    int col;
    int cells[CELLS][2]; /* Row and column in the box. */
};

/* The falling block. */
extern struct falling_t falling;

void clear_field(void);
/* Puts a new block at the top. Returns 0 when it does not fit. */
int drop_in(int new_kind);
/* Moves the block when it fits, and returns 1 when it moves. */
int move(int r, int k);
/* Turns the cells c of a block a quarter clockwise in their box. */
void turn(int c[][2], int kind);
/* Turns the falling block when it fits. */
void rotate(void);
/* Puts the falling block into the field. */
void settle(void);
/* Removes the full rows, and returns their number. */
int clear_rows(void);

#endif /* FIELD_H */
