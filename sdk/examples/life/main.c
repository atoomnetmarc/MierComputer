/**
 * @file main.c
 * @brief Conway's Game of Life that draws with terminal escape sequences.
 *
 * The field of 32 x 12 cells starts random, and its edges connect to the
 * opposite edges. A cell with 3 neighbours lives in the next generation, and
 * a cell with 2 neighbours stays as it is. The other cells are dead. A new
 * field starts when the generations repeat, or after 1000 generations. A key
 * stops the program.
 *
 * A row is one int, so that the bit operations count the neighbours of 32
 * cells at once. The program sends only the cells that change, because the
 * UART sends about 1 byte per ms at 9600 baud. It uses no / and *, see
 * miercomputer.c.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#include "miercomputer.h"

#define ROWS 12
#define COLS 32
#define ESC  "\033"

#define PLAIN ESC "[0m"
#define GREEN ESC "[32m"

#define MAX_GENERATIONS 1000
/* Generations between two copies to old[]. A power of 2, and the longest repeat that the program
   finds. */
#define OLD_GENERATIONS 32

/* Bit 31 of a row is the cell in column 0, and bit 0 the cell in column 31. */
static unsigned int field[ROWS];
static unsigned int next[ROWS];
static unsigned int old[ROWS];

/* Xorshift generator with 32 bits. */
static unsigned int next_random(void)
{
    static unsigned int seed = 2463534242U;

    seed ^= seed << 13;
    seed ^= seed >> 17;
    seed ^= seed << 5;
    return seed;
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
}

/* The frame with the DEC line drawing characters: l q k on top, x at the sides, m q j below. */
static void draw_frame(void)
{
    put_str(ESC "(0" ESC "[Hl");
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

/* Draws the cells that are 1 in changed on the row below the cursor: a block when the bit in alive
   is 1. The block is the DEC line drawing character a. A cell is 2 characters wide, so that it is
   about square. The cursor moves to the right over the other cells, because this takes about half
   the time of move_to. The loop tests bit 31 as the sign and shifts left, because this takes fewer
   instructions than & and >>. */
static void draw_row(unsigned int changed, unsigned int alive)
{
    int gap = 1; /* Columns from the cursor to the cell of bit 31. */

    put_str("\r\n");
    while (changed) {
        /* Skips 8 cells at once. */
        while (changed < 0x01000000) {
            changed <<= 8;
            alive <<= 8;
            gap += 16;
        }
        if ((int)changed < 0) {
            int c = (int)alive < 0 ? 'a' : ' ';

            if (gap) {
                put_str(ESC "[");
                put_small(gap);
                putchar('C');
            }
            putchar(c);
            putchar(c);
            gap = 0;
        } else {
            gap += 2;
        }
        changed <<= 1;
        alive <<= 1;
    }
}

static void draw_next(void)
{
    put_str(ESC "[H" ESC "(0");
    for (int r = 0; r < ROWS; r++) {
        draw_row(next[r] ^ field[r], next[r]);
    }
    put_str(ESC "(B");
}

/* Fills next[] with a quarter of the cells alive. */
static void random_next(void)
{
    for (int r = 0; r < ROWS; r++) {
        next[r] = next_random();
        next[r] &= next_random();
    }
}

/* Each bit of ones and twos is the binary digit of a count of cells. */
static void calculate_next(void)
{
    for (int r = 0; r < ROWS; r++) {
        unsigned int above = field[r ? r - 1 : ROWS - 1];
        unsigned int here = field[r];
        unsigned int below = field[r < ROWS - 1 ? r + 1 : 0];
        unsigned int left;
        unsigned int right;
        unsigned int ones_above;
        unsigned int twos_above;
        unsigned int ones_here;
        unsigned int twos_here;
        unsigned int ones_below;
        unsigned int twos_below;
        unsigned int ones;
        unsigned int carry;

        left = above << 1 | above >> 31;
        right = above >> 1 | above << 31;
        ones_above = left ^ above ^ right;
        twos_above = (left & right) | (above & (left | right));
        left = here << 1 | here >> 31;
        right = here >> 1 | here << 31;
        ones_here = left ^ right;
        twos_here = left & right;
        left = below << 1 | below >> 31;
        right = below >> 1 | below << 31;
        ones_below = left ^ below ^ right;
        twos_below = (left & right) | (below & (left | right));

        ones = ones_above ^ ones_here ^ ones_below;
        carry = (ones_above & ones_below) | (ones_here & (ones_above | ones_below));
        /* 2 or 3 neighbours: exactly one of the 4 twos is 1. */
        next[r] = (twos_above ^ twos_here ^ twos_below ^ carry) &
                  ~((twos_above & twos_here) | (twos_below & carry)) & (ones | here);
    }
}

/* Makes next[] the field. Returns 1 when it is equal to old[]. */
static int step(void)
{
    int equal = 1;

    for (int r = 0; r < ROWS; r++) {
        field[r] = next[r];
        if (field[r] != old[r]) {
            equal = 0;
        }
    }
    return equal;
}

/* Runs one random field until it repeats, or until a key. */
static void run(void)
{
    random_next();
    for (int generation = 0; generation <= MAX_GENERATIONS; generation++) {
        draw_next();
        move_to(ROWS + 3, 33);
        put_int(generation);
        if (step() || UART_STATUS & 1) {
            return;
        }
        if (!(generation & (OLD_GENERATIONS - 1))) {
            for (int r = 0; r < ROWS; r++) {
                old[r] = field[r];
            }
        }
        calculate_next();
    }
}

int main(void)
{
    put_str(PLAIN ESC "[2J" ESC "[?25l");
    draw_frame();
    move_to(ROWS + 3, 2);
    put_str("MierComputer LIFE   Generation            Press a key to stop" GREEN);
    do {
        move_to(ROWS + 3, 33);
        put_str("    ");
        run();
    } while (!(UART_STATUS & 1));
    move_to(ROWS + 4, 1);
    put_str(PLAIN ESC "[?25h\n");
    return 0;
}
