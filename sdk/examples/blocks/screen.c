/**
 * @file screen.c
 * @brief Draws the game with terminal escape sequences.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#include "screen.h"

#include "field.h"
#include "miercomputer.h"
#include "shapes.h"

/* Screen position of the next block. */
#define NEXT_ROW 10
#define NEXT_COL 28

/* Screen position of the list of blocks: the column, and the row of each box. */
#define LIST_COL 50
static const unsigned char list_rows[KINDS] = {1, 4, 8, 12, 15, 17, 21};

/* The styles that are not in shapes[]. */
static const char *const styles[] = {
    [PLAIN] = "0", [BOLD] = "0;1", [INVERSE] = "0;7", [TITLE] = "0;1;33"};

static int style = -1;
/* Cursor after the last cell_at, so that the next cell to the right needs no move. Row 0 when
   unknown. */
static int cursor_row;
static int cursor_col;

/* Sends a style only when it changes, because a full field has many cells of one style. */
static void set_style(int s)
{
    if (s != style) {
        put_str(ESC "[");
        put_str(styles[s] ? styles[s] : shapes[s - 1].style);
        putchar('m');
        style = s;
    }
}

/* Writes n < 100 in decimal, faster than put_int, which tests 10 powers of 10. */
static void put_small(int n)
{
    int tens = '0';

    while (n >= 10) {
        n -= 10;
        tens++;
    }
    if (tens != '0') {
        putchar(tens);
    }
    putchar('0' + n);
}

static void move_to(int r, int c)
{
    put_str(ESC "[");
    put_small(r);
    putchar(';');
    put_small(c);
    putchar('H');
    cursor_row = 0;
}

void text_at(int r, int c, int s, const char *text)
{
    move_to(r, c);
    set_style(s);
    put_str(text);
}

static void number_at(int r, int c, int n)
{
    move_to(r, c);
    set_style(BOLD);
    put_int(n);
}

/* A cell is 2 characters wide, so that it is about square. */
static void cell_at(int r, int c, int color)
{
    if (r != cursor_row || c != cursor_col) {
        move_to(r, c);
    }
    set_style(color);
    put_str("  ");
    cursor_row = r;
    cursor_col = c + 2;
}

void draw_cell(int r, int c, int color) { cell_at(r + 2, (c << 1) + 2, color); }

void draw_field(void)
{
    for (int r = 0; r < ROWS; r++) {
        move_to(r + 2, 2);
        for (int c = 0; c < COLS; c++) {
            set_style(field[r][c]);
            put_str("  ");
        }
    }
}

/* The frame with the DEC line drawing characters: l q k on top, x at the sides, m q j below. */
static void draw_frame(void)
{
    set_style(PLAIN);
    put_str(ESC "(0");
    move_to(1, 1);
    putchar('l');
    for (int c = 0; c < COLS << 1; c++) {
        putchar('q');
    }
    putchar('k');
    for (int r = 2; r < ROWS + 2; r++) {
        move_to(r, 1);
        putchar('x');
        move_to(r, (COLS << 1) + 2);
        putchar('x');
    }
    move_to(ROWS + 2, 1);
    putchar('m');
    for (int c = 0; c < COLS << 1; c++) {
        putchar('q');
    }
    putchar('j');
    put_str(ESC "(B");
}

static void draw_panel(void)
{
    text_at(2, 26, TITLE, "MierComputer BLOCKS");
    text_at(4, 26, PLAIN, "Score");
    text_at(6, 26, PLAIN, "Rows");
    text_at(9, 26, PLAIN, "Next");
    text_at(15, 26, PLAIN, "a d    left, right");
    text_at(16, 26, PLAIN, "s      down");
    text_at(17, 26, PLAIN, "w      rotate");
    text_at(18, 26, PLAIN, "space  drop");
    text_at(19, 26, PLAIN, "p      pause");
    text_at(20, 26, PLAIN, "q      quit");
}

/* The list with the shape and the name of each block. The I lies flat, so that the list fits on 24
   rows. */
static void draw_list(void)
{
    text_at(1, LIST_COL, PLAIN, "Meet the blocks");
    for (int i = 0; i < KINDS; i++) {
        int flat = shapes[i].size == BOX;

        for (int j = 0; j < CELLS; j++) {
            const unsigned char *cell = shapes[i].cells[j];

            cell_at(list_rows[i] + cell[flat], LIST_COL + (cell[!flat] << 1), i + 1);
        }
        text_at(list_rows[i] + 1, LIST_COL + 9, PLAIN, shapes[i].name);
    }
}

void draw_numbers(int score, int lines)
{
    number_at(4, 33, score);
    number_at(6, 33, lines);
}

void draw_next(int kind)
{
    const struct shape_t *s = &shapes[kind];

    for (int r = 0; r < BOX; r++) {
        text_at(NEXT_ROW + r, NEXT_COL, PLAIN, "      ");
    }
    for (int i = 0; i < CELLS; i++) {
        cell_at(NEXT_ROW + s->cells[i][0], NEXT_COL + (s->cells[i][1] << 1), kind + 1);
    }
}

void draw_screen(void)
{
    put_str(ESC "[0m" ESC "[2J" ESC "[?25l");
    style = PLAIN;
    draw_frame();
    draw_panel();
    draw_list();
}
