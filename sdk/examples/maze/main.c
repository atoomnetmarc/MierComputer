/**
 * @file main.c
 * @brief A maze that digs itself, drawn with terminal escape sequences.
 *
 * The maze has 15 x 10 rooms and exactly one way between two rooms. The walk
 * goes from a random room to a random exit, at least 12 rooms away. The way
 * back to the start is green, and dead ends are red. Keys: w up, a left,
 * s down, d right, q quit. A demo digs mazes and finds the exit until a key
 * starts the game.
 *
 * The program sends only the cells that change, because the UART sends about
 * 1 byte per ms at 9600 baud. It uses no / and *, see miercomputer.c.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#include "miercomputer.h"

#define ESC "\033"

/* A position is an index in field[]: the row in bits 9-5, the column in bits 4-0. The rooms are at
   the even rows 2 - LAST_ROW and the even columns 2 - 30. The cell between two rooms is a door or
   a wall. Column 0, row 0 and row LAST_ROW + 2 are the edge, 2 cells from the outer rooms. */
#define ROW_SHIFT  5
#define ROW        (1 << ROW_SHIFT)
#define LAST_ROW   20
#define FIELD_SIZE ((LAST_ROW + 3) << ROW_SHIFT)

/* The bits of a position that are not 0 for a room. */
#define ROOM_MASK ((30 << ROW_SHIFT) + 30)

/* Cells between the start and the exit at least, rows plus columns: 12 rooms. */
#define EXIT_DISTANCE 24

/* Contents of a cell. */
#define WALL 0
#define EDGE 1
#define OPEN 2
#define BACK 3 /* A door on the way back to the start. */
#define DEAD 4 /* A door to a dead end. */

/* A cell on the screen. */
#define BACK_CELL   ESC "[0;42m  "
#define DEAD_CELL   ESC "[0;41m  "
#define EXIT_CELL   ESC "[0;43m  "
#define WALKER_CELL ESC "[0;1;42mOO"

#define PLAIN      ESC "[0m"
#define INVERSE    ESC "[0;7m"
#define YELLOW     ESC "[0;1;33m"
#define OPEN_STYLE ESC "[0;44m"

#define TEXT_ROW 22

/* Passes of the key loop between two mazes of the demo, about 2 s. */
#define DEMO_DELAY 3390

static unsigned char field[FIELD_SIZE];
static int position;
static int exit_position;
static int steps;
static int distance; /* Steps on the way back to the start. */
static unsigned short seed = 1;

static int key_waiting(void) { return UART_STATUS & 1; }

/* Galois LFSR with 16 bits. */
static int next_random(void)
{
    int bit = seed & 1;

    seed >>= 1;
    if (bit) {
        seed ^= 0xB400;
    }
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

/* A cell is 2 characters wide, so that it is about square. */
static void draw_cell(int pos, const char *text)
{
    move_to(pos >> ROW_SHIFT, ((pos & (ROW - 1)) << 1) - 1);
    put_str(text);
}

/* Draws the cell and the next cell in the direction. Moves from the first cell to the second with
   relative moves, because this takes less time than move_to. */
static void draw_pair(int pos, int direction, const char *text)
{
    if (direction < 0) {
        pos += direction;
        direction = -direction;
    }
    draw_cell(pos, text);
    if (direction == ROW) {
        put_str(ESC "[B" ESC "[2D");
    }
    put_str(text);
}

/* Replaces the text below the keys. */
static void draw_status(const char *text)
{
    move_to(TEXT_ROW + 1, 3);
    put_str(PLAIN ESC "[K");
    put_str(text);
}

/* Returns a random direction in which the cell has the given content, or 0 when there is none. The
   cell is the next room when room is 1, and the cell before it when room is 0. */
static int find(int content, int room)
{
    static const signed char directions[] = {-ROW, -1, ROW, 1};
    int first;

    /* One call gives one new bit. */
    next_random();
    first = next_random();
    for (int i = 0; i < 4; i++) {
        int direction = directions[(first + i) & 3];

        int pos = position + direction;

        if (room) {
            pos += direction;
        }
        if (field[pos] == content) {
            return direction;
        }
    }
    return 0;
}

static void init_field(void)
{
    for (int pos = 0; pos < FIELD_SIZE; pos++) {
        field[pos] = WALL;
    }
    for (int c = 0; c < ROW; c++) {
        field[c] = EDGE;
        field[FIELD_SIZE - ROW + c] = EDGE;
    }
    for (int r = ROW; r < FIELD_SIZE; r += ROW) {
        field[r] = EDGE;
    }
}

static int random_room(void)
{
    int pos;

    do {
        /* One call gives one new bit. */
        for (int i = 0; i < 10; i++) {
            next_random();
        }
        pos = seed & ROOM_MASK;
    } while (pos >= FIELD_SIZE || field[pos] == EDGE);
    return pos;
}

/* Puts the start and the exit in random rooms that are far apart. */
static void place_rooms(void)
{
    int rows;
    int cols;

    position = random_room();
    do {
        exit_position = position;
        position = random_room();
        rows = (position >> ROW_SHIFT) - (exit_position >> ROW_SHIFT);
        cols = (position & (ROW - 1)) - (exit_position & (ROW - 1));
    } while ((rows < 0 ? -rows : rows) + (cols < 0 ? -cols : cols) < EXIT_DISTANCE);
}

/* Digs from room to room in random directions. Goes back when all rooms around are open, until it
   is at the start again. */
static void dig(void)
{
    put_str(PLAIN ESC "[2J");
    move_to(TEXT_ROW, 3);
    put_str(YELLOW "MierComputer MAZE" PLAIN "   w a s d  walk   q  quit");
    draw_status(key_waiting() ? "" : INVERSE " DEMO - press a key ");
    init_field();
    place_rooms();
    field[position] = OPEN;
    /* All cells of dig have this style, so that a cell is only 2 spaces. */
    put_str(OPEN_STYLE);
    draw_cell(position, "  ");
    for (;;) {
        int direction = find(WALL, 1);

        if (direction) {
            field[position + direction] = BACK;
            draw_pair(position + direction, direction, "  ");
            position += direction + direction;
            field[position] = OPEN;
        } else {
            direction = find(BACK, 0);
            if (!direction) {
                break;
            }
            field[position + direction] = OPEN;
            position += direction + direction;
        }
        /* The time of the key changes the rest of the maze. */
        if (key_waiting()) {
            next_random();
        }
    }
    steps = 0;
    distance = 0;
    draw_cell(exit_position, EXIT_CELL);
    draw_cell(position, WALKER_CELL);
}

/* Walks through a door to the next room. */
static void walk(int direction)
{
    int door = position + direction;
    int back = field[door] == BACK;
    const char *text = back ? DEAD_CELL : BACK_CELL;

    field[door] = back ? DEAD : BACK;
    distance += back ? -1 : 1;
    steps++;
    draw_pair(position, direction, text);
    position = door + direction;
    draw_cell(position, WALKER_CELL);
}

/* Walks to the exit, or until a key. Takes each door once, and goes back from a dead end. The key
   stays in the UART buffer. */
static void demo(void)
{
    while (position != exit_position) {
        int direction = find(OPEN, 0);

        if (key_waiting()) {
            return;
        }
        walk(direction ? direction : find(BACK, 0));
    }
    for (int ticks = 0; ticks < DEMO_DELAY && !key_waiting(); ticks++) {
        next_random();
    }
}

/* Returns the direction of key k, or 0 for another key. */
static int key_direction(int k)
{
    switch (k) {
        case 'w':
            return -ROW;
        case 'a':
            return -1;
        case 's':
            return ROW;
        case 'd':
            return 1;
        default:
            return 0;
    }
}

/* Runs the game until the exit or until the player quits. */
static void play(void)
{
    static const char goal[] = "Walk to the yellow exit.";

    draw_status(goal);
    while (position != exit_position) {
        int k = getchar();
        int direction = key_direction(k);

        if (k == 'q') {
            draw_status(INVERSE " QUIT? y / n ");
            if (getchar() == 'y') {
                draw_status("");
                return;
            }
            draw_status(goal);
        }
        if (direction && field[position + direction] != WALL) {
            walk(direction);
        }
    }
    draw_status(INVERSE " EXIT FOUND " PLAIN " Steps: ");
    put_int(steps);
    put_str("   Shortest way: ");
    put_int(distance);
}

int main(void)
{
    put_str(ESC "[?25l");
    dig();
    while (!key_waiting()) {
        demo();
        dig();
    }
    getchar();
    play();
    put_str(ESC "[?25h\n");
    return 0;
}
