/**
 * @file main.c
 * @brief A falling-blocks game that draws with terminal escape sequences.
 *
 * Blocks of 4 cells fall into a field of 10 x 20 cells. A full row
 * disappears. The game ends when a new block does not fit. Keys: a left,
 * d right, s down, w rotate, space drop, p pause, q quit. A demo plays the
 * game until a key starts it.
 *
 * The game uses cursor positions, 256 colors, bold, inverse, a hidden cursor
 * and the DEC line drawing characters. It sends only the cells that
 * change, because the UART sends about 1 byte per ms at 9600 baud. It
 * uses no / and *, see miercomputer.c.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#include "miercomputer.h"

#include "demo.h"
#include "field.h"
#include "random.h"
#include "screen.h"
#include "shapes.h"

/* Main loop passes between two falls of the block at the start, and the
   decrease per full row. */
#define SPEED_START 2810
#define SPEED_STEP  64
#define SPEED_MIN   790

/* Main loop passes between two keys of the demo. A power of 2. */
#define DEMO_PASSES 128
/* A demo game ends after this number of full rows, so that all styles of play have a turn. */
#define DEMO_ROWS 100

/* Points for 0 - 4 full rows at once. */
static const int points[] = {0, 1, 3, 6, 10};

static int next_kind;
static int score;
static int lines;
static int speed;

/* Three new bits for each kind, so that a kind does not depend on the kind before it. */
static int random_kind(void)
{
    int k;

    do {
        next_random();
        next_random();
        k = next_random() & 7;
    } while (k >= KINDS);
    return k;
}

/* Starts the next block at the top. Returns 0 when it does not fit. */
static int spawn(void)
{
    int new_kind = next_kind;

    next_kind = random_kind();
    demo_start(next_kind);
    draw_next(next_kind);
    return drop_in(new_kind);
}

/* Puts the block into the field. Returns 0 when the next block does not fit. */
static int land(void)
{
    int full;

    settle();
    full = clear_rows();
    if (full) {
        score += points[full];
        lines += full;
        draw_numbers(score, lines);
    }
    for (; full && speed > SPEED_MIN; full--) {
        speed -= SPEED_STEP;
    }
    return spawn();
}

/* Returns 1 when the next key is y. The text is outside the field, so that the field stays. */
static int confirm_quit(void)
{
    int k;

    text_at(22, 26, INVERSE, " QUIT? y / n ");
    k = getchar();
    text_at(22, 26, PLAIN, "             ");
    return k == 'y';
}

/* Waits for p. Returns 0 when the player quits. */
static int pause_game(void)
{
    int k;

    do {
        text_at(22, 26, INVERSE, " PAUSED ");
        k = getchar();
        if (k == 'q' && confirm_quit()) {
            return 0;
        }
    } while (k != 'p');
    text_at(22, 26, PLAIN, "        ");
    return 1;
}

/* Returns 0 when the game ends. */
static int key(int k)
{
    switch (k) {
        case 'a':
            move(falling.row, falling.col - 1);
            break;
        case 'd':
            move(falling.row, falling.col + 1);
            break;
        case 's':
            if (!move(falling.row + 1, falling.col)) {
                return land();
            }
            break;
        case 'w':
            rotate();
            break;
        case ' ':
            while (move(falling.row + 1, falling.col)) {
            }
            return land();
        case 'p':
            return pause_game();
        case 'q':
            return !confirm_quit();
        default:
            break;
    }
    return 1;
}

static void start_game(void)
{
    clear_field();
    score = 0;
    lines = 0;
    speed = SPEED_START;
    draw_screen();
    draw_numbers(score, lines);
    next_kind = random_kind();
}

/* Plays until the game ends. A key also ends the demo. */
static void play(int demo)
{
    int ticks = 0;

    if (!spawn()) {
        return;
    }
    for (;;) {
        if (UART_STATUS & 1) {
            if (demo) {
                /* The time until the key gives the seed of the game. */
                while (ticks--) {
                    next_random();
                }
                return;
            }
            if (!key(getchar())) {
                return;
            }
        }
        if (demo && !(ticks & (DEMO_PASSES - 1)) && (!key(demo_key()) || lines >= DEMO_ROWS)) {
            return;
        }
        if (++ticks >= speed) {
            ticks = 0;
            if (!move(falling.row + 1, falling.col) && !land()) {
                return;
            }
        }
    }
}

int main(void)
{
    do {
        start_game();
        text_at(22, 26, INVERSE, " DEMO - press a key ");
        text_at(23, 26, PLAIN, demo_new_game());
        play(1);
    } while (!(UART_STATUS & 1));
    getchar();
    start_game();
    play(0);
    text_at(11, 6, INVERSE, " GAME OVER ");
    text_at(ROWS + 3, 1, PLAIN, ESC "[?25h");
    putchar('\n');
    return 0;
}
