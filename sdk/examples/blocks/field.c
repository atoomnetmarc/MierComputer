/**
 * @file field.c
 * @brief The field and the falling block.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#include "field.h"

#include "screen.h"

unsigned char field[ROWS][16];

struct falling_t falling;

void clear_field(void)
{
    for (int r = 0; r < ROWS; r++) {
        for (int c = 0; c < COLS; c++) {
            field[r][c] = 0;
        }
    }
}

static void draw_block(void)
{
    for (int i = 0; i < CELLS; i++) {
        draw_cell(falling.row + falling.cells[i][0], falling.col + falling.cells[i][1],
                  falling.kind + 1);
    }
}

/* Returns 1 when the cells c fit in the field with their box at row r, column k. */
static int fits(int r, int k, int c[][2])
{
    for (int i = 0; i < CELLS; i++) {
        int fr = r + c[i][0];
        int fc = k + c[i][1];

        if (fc < 0 || fc >= COLS || fr >= ROWS || field[fr][fc]) {
            return 0;
        }
    }
    return 1;
}

/* Marks in field[] during place(): a cell of the new block, and a cell of the old and new block. */
#define NEW  0x80
#define BOTH 0x81

/* Puts the block at row r, column k with cells c when it fits, and returns 1 when it does. Draws
   only the cells that change: a cell under the old and the new block stays. Marks in field[] find
   these cells with one test per cell. */
static int place(int r, int k, int c[][2])
{
    if (!fits(r, k, c)) {
        return 0;
    }
    for (int i = 0; i < CELLS; i++) {
        field[r + c[i][0]][k + c[i][1]] = NEW;
    }
    for (int i = 0; i < CELLS; i++) {
        unsigned char *f =
            &field[falling.row + falling.cells[i][0]][falling.col + falling.cells[i][1]];

        if (*f == NEW) {
            *f = BOTH;
        } else {
            draw_cell(falling.row + falling.cells[i][0], falling.col + falling.cells[i][1], PLAIN);
        }
    }
    for (int i = 0; i < CELLS; i++) {
        unsigned char *f = &field[r + c[i][0]][k + c[i][1]];

        if (*f == NEW) {
            draw_cell(r + c[i][0], k + c[i][1], falling.kind + 1);
        }
        *f = 0;
    }
    falling.row = r;
    falling.col = k;
    for (int i = 0; i < CELLS; i++) {
        falling.cells[i][0] = c[i][0];
        falling.cells[i][1] = c[i][1];
    }
    return 1;
}

int move(int r, int k) { return place(r, k, falling.cells); }

/* Row r, column c goes to row c, column size - 1 - r. */
void turn(int c[][2], int kind)
{
    int last = shapes[kind].size - 1;

    for (int i = 0; i < CELLS; i++) {
        int r = c[i][0];

        c[i][0] = c[i][1];
        c[i][1] = last - r;
    }
}

void rotate(void)
{
    int turned[CELLS][2];

    for (int i = 0; i < CELLS; i++) {
        turned[i][0] = falling.cells[i][0];
        turned[i][1] = falling.cells[i][1];
    }
    turn(turned, falling.kind);
    place(falling.row, falling.col, turned);
}

int drop_in(int new_kind)
{
    falling.kind = new_kind;
    falling.row = 0;
    falling.col = (COLS - shapes[falling.kind].size) >> 1;
    for (int i = 0; i < CELLS; i++) {
        falling.cells[i][0] = shapes[falling.kind].cells[i][0];
        falling.cells[i][1] = shapes[falling.kind].cells[i][1];
    }
    if (!fits(falling.row, falling.col, falling.cells)) {
        return 0;
    }
    draw_block();
    return 1;
}

void settle(void)
{
    for (int i = 0; i < CELLS; i++) {
        field[falling.row + falling.cells[i][0]][falling.col + falling.cells[i][1]] =
            (unsigned char)(falling.kind + 1);
    }
}

static int row_full(int r)
{
    for (int c = 0; c < COLS; c++) {
        if (!field[r][c]) {
            return 0;
        }
    }
    return 1;
}

/* The rows above each full row move down. */
int clear_rows(void)
{
    int full = 0;

    for (int r = ROWS - 1; r >= 0;) {
        if (!row_full(r)) {
            r--;
            continue;
        }
        for (int above = r; above > 0; above--) {
            for (int c = 0; c < COLS; c++) {
                field[above][c] = field[above - 1][c];
            }
        }
        for (int c = 0; c < COLS; c++) {
            field[0][c] = 0;
        }
        full++;
    }
    if (full) {
        draw_field();
    }
    return full;
}
