/**
 * @file main.c
 * @brief A game with a column of ants that draws with terminal escape sequences.
 *
 * The lead ant walks through a field of 24 x 18 cells. Each crumb adds an ant
 * to the column behind it and makes the column faster. In the nest, the first
 * ant with a crumb gives 1 point, the second 2 points, and so on, so that a
 * long column is worth more. After each delivery, an antlion digs a pit in the
 * field. A delivery of 5 crumbs or more also gives a leaf, which covers one pit
 * when the lead ant walks into it. The game ends when the lead ant walks into
 * the wall, the column, or a pit without a leaf. Keys: w up, a left, s down,
 * d right, p pause, q quit. A demo plays the game until a key starts it.
 *
 * A step sends at most 3 cells, for any length of the column, because the UART
 * sends about 1 byte per ms at 9600 baud. The game uses no / and *, see
 * miercomputer.c.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#include "miercomputer.h"

#define ROWS 18
#define COLS 24
#define ESC  "\033"

/* A position is an index in field[]: the row in bits 9-5, the column in bits 4-0. Row 0, row
   ROWS + 1 and the columns outside 1 - COLS are wall. */
#define ROW_SHIFT  5
#define ROW        (1 << ROW_SHIFT)
#define FIELD_SIZE ((ROWS + 2) << ROW_SHIFT)
#define NEST_POS   ((9 << ROW_SHIFT) + 12)

/* Contents of a cell. */
#define EMPTY 0
#define CRUMB 1
#define NEST  2
#define PIT   3
#define ANT   4
#define WALL  5

/* SGR parameters. */
#define PLAIN   "0"
#define BOLD    "0;1"
#define INVERSE "0;7"
#define YELLOW  "0;1;33"
#define GREEN   "0;1;32"
#define RED     "0;1;31"

/* Passes of the key loop per step at the start, and the decrease per crumb. */
#define DELAY_START 905
#define DELAY_STEP  13
#define DELAY_MIN   244

/* Crumbs in one delivery that give a leaf. */
#define LEAF_CRUMBS 5

/* Pits in the field at most, so that drop_pit always finds a cell. */
#define PITS_MAX 20

/* Room for an ant in each cell. A power of 2, so that the index wraps with a mask. */
#define TRAIL_MASK 511

static unsigned char field[FIELD_SIZE];

/* The positions of the ants. trail[head] is the lead ant, trail[tail] the last ant. */
static unsigned short trail[TRAIL_MASK + 1];
static int head;
static int tail;
static int length; /* Ants in the field. */
static int grow;   /* Ants that still join at the tail, one per step. */

/* The step of the lead ant in field[]: -ROW, ROW, -1 or 1, or 0 in the nest. */
static int direction;
static int position;

static int score;
static int leaves;
static int pits;
static int delay;
static int crumb; /* The position of the crumb. */
static unsigned short seed = 1;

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

static void set_style(const char *style)
{
    put_str(ESC "[");
    put_str(style);
    putchar('m');
}

static void text_at(int r, int c, const char *style, const char *text)
{
    move_to(r, c);
    set_style(style);
    put_str(text);
}

/* The spaces erase the last digits of a longer number. */
static void number_at(int r, int c, int n)
{
    move_to(r, c);
    set_style(BOLD);
    put_int(n);
    put_str("  ");
}

/* A cell is 2 characters wide, so that it is about square. */
static void move_to_cell(int pos) { move_to((pos >> ROW_SHIFT) + 1, (pos & (ROW - 1)) << 1); }

static void draw_cell(int pos, const char *style, const char *text)
{
    move_to_cell(pos);
    set_style(style);
    put_str(text);
}

/* The frame with the DEC line drawing characters: l q k on top, x at the sides, m q j below. */
static void draw_frame(void)
{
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

static void draw_score(void) { number_at(4, 62, score); }

static void draw_crumbs(int n) { number_at(5, 62, n); }

static void draw_leaves(void) { number_at(6, 62, leaves); }

static void draw_panel(void)
{
    text_at(2, 54, YELLOW, "MierComputer ANTS");
    text_at(4, 54, PLAIN, "Score");
    text_at(5, 54, PLAIN, "Crumbs");
    text_at(6, 54, PLAIN, "Leaves");
    text_at(8, 54, YELLOW, "::");
    put_str(ESC "[0m  crumb");
    text_at(9, 54, GREEN, "/\\");
    put_str(ESC "[0m  nest");
    text_at(10, 54, RED, "\\/");
    put_str(ESC "[0m  pit of an antlion");
    text_at(12, 54, PLAIN, "Bring crumbs to the nest.");
    text_at(13, 54, PLAIN, "A long column pays more.");
    text_at(14, 54, PLAIN, "5 crumbs also pay a leaf.");
    text_at(15, 54, PLAIN, "A leaf covers a pit.");
    text_at(17, 54, PLAIN, "w a s d  walk");
    text_at(18, 54, PLAIN, "p        pause");
    text_at(19, 54, PLAIN, "q        quit");
    draw_score();
    draw_crumbs(0);
    draw_leaves();
}

static void init_field(void)
{
    for (int pos = 0; pos < FIELD_SIZE; pos++) {
        field[pos] = EMPTY;
    }
    for (int c = 0; c < ROW; c++) {
        field[c] = WALL;
        field[FIELD_SIZE - ROW + c] = WALL;
    }
    for (int r = ROW; r < FIELD_SIZE - ROW; r += ROW) {
        field[r] = WALL;
        for (int c = COLS + 1; c < ROW; c++) {
            field[r + c] = WALL;
        }
    }
    field[NEST_POS] = NEST;
}

/* Puts a crumb in a random empty cell. */
static void drop_crumb(void)
{
    int pos;

    do {
        pos = next_random() & 1023;
    } while (pos >= FIELD_SIZE || field[pos] != EMPTY);
    field[pos] = CRUMB;
    crumb = pos;
    draw_cell(pos, YELLOW, "::");
}

/* Returns 1 when no cell around pos is a wall, the nest or a pit. */
static int is_open(int pos)
{
    for (int r = pos - ROW; r <= pos + ROW; r += ROW) {
        for (int c = r - 1; c <= r + 1; c++) {
            if (field[c] >= NEST) {
                return 0;
            }
        }
    }
    return 1;
}

/* Digs a pit in a random empty cell. A pit has open cells around it, so that pits never close off
   a part of the field. */
static void drop_pit(void)
{
    int pos;

    if (pits == PITS_MAX) {
        return;
    }
    do {
        pos = next_random() & 1023;
    } while (pos >= FIELD_SIZE || field[pos] != EMPTY || !is_open(pos));
    field[pos] = PIT;
    pits++;
    draw_cell(pos, RED, "\\/");
}

/* Removes the last ant from the field. */
static void remove_tail(void)
{
    int pos = trail[tail];

    tail = (tail + 1) & TRAIL_MASK;
    length--;
    field[pos] = EMPTY;
    move_to_cell(pos);
    put_str("  ");
}

/* The next column starts in the nest with only the lead ant. */
static void enter_nest(void)
{
    direction = 0;
    position = NEST_POS;
    grow = 1;
}

/* The column walks into the nest. The lead ant has no crumb. */
static void deliver(void)
{
    int crumbs = length + grow - 1;

    for (int points = 1; points <= crumbs; points++) {
        score += points;
        if (length) {
            remove_tail();
        }
        draw_score();
        draw_crumbs(crumbs - points);
    }
    while (length) {
        remove_tail();
    }
    if (crumbs) {
        drop_pit();
    }
    if (crumbs >= LEAF_CRUMBS) {
        leaves++;
        draw_leaves();
    }
    enter_nest();
}

/* Moves the column one cell. Returns 0 when the lead ant walks into the wall, the column, or a pit
   without a leaf. */
static int step(void)
{
    int next = position + direction;
    int cell;

    next_random();
    if (field[next] == NEST) {
        deliver();
        return 1;
    }
    /* The last ant leaves its cell before the lead ant enters the next cell. */
    if (grow) {
        grow--;
    } else {
        remove_tail();
    }
    cell = field[next];
    if (cell >= ANT) {
        return 0;
    }
    if (cell == PIT) {
        if (!leaves) {
            return 0;
        }
        leaves--;
        pits--;
        draw_leaves();
    }
    if (length) {
        draw_cell(position, PLAIN, "o:");
    }
    head = (head + 1) & TRAIL_MASK;
    trail[head] = (unsigned short)next;
    length++;
    field[next] = ANT;
    position = next;
    draw_cell(next, BOLD, "OO");
    if (cell == CRUMB) {
        grow++;
        draw_crumbs(length + grow - 1);
        if (delay > DELAY_MIN) {
            delay -= DELAY_STEP;
        }
        drop_crumb();
    }
    return 1;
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

/* Returns 1 when the next key is y. The text is outside the field, so that the field stays. */
static int confirm_quit(void)
{
    int k;

    text_at(21, 54, INVERSE, " QUIT? y / n ");
    k = getchar();
    text_at(21, 54, PLAIN, "             ");
    return k == 'y';
}

/* Waits for p. Returns 0 when the player quits. */
static int pause_game(void)
{
    int k;

    do {
        text_at(21, 54, INVERSE, " PAUSED ");
        k = getchar();
        if (k == 'q' && confirm_quit()) {
            return 0;
        }
    } while (k != 'p');
    text_at(21, 54, PLAIN, "        ");
    return 1;
}

/* Runs the game until the column stops or the player quits. */
static void play(void)
{
    do {
        int turn = 0;

        /* One turn per step: the UART buffer keeps the keys for the next steps. In the nest, the
           lead ant waits for a direction. */
        for (int ticks = 0; ticks < delay || !(direction | turn); ticks++) {
            if (!turn && UART_STATUS & 1) {
                int k = getchar();

                if ((k == 'q' && confirm_quit()) || (k == 'p' && !pause_game())) {
                    return;
                }
                turn = key_direction(k);
                /* The column does not turn back into itself. */
                if (turn == direction || turn == -direction) {
                    turn = 0;
                }
            }
        }
        if (turn) {
            direction = turn;
        }
    } while (step());
}

/* Returns the number of steps between two cells without obstacles. */
static int distance(int a, int b)
{
    int rows = (a >> ROW_SHIFT) - (b >> ROW_SHIFT);
    int cols = (a & (ROW - 1)) - (b & (ROW - 1));

    return (rows < 0 ? -rows : rows) + (cols < 0 ? -cols : cols);
}

/* Returns the direction of the free cell nearest to the crumb, or to the nest when the column has
   the crumbs for a leaf. Returns the current direction when no cell is free. */
static int demo_direction(void)
{
    static const signed char directions[] = {-ROW, -1, ROW, 1};
    int target = length + grow > LEAF_CRUMBS ? NEST_POS : crumb;
    int best = direction;
    int best_distance = ROWS + COLS;
    int first = next_random();

    /* The random first direction decides between equal distances, so that the column does not walk
       in circles. */
    for (int i = 0; i < 4; i++) {
        int turn = directions[(first + i) & 3];
        int next = position + turn;
        int d = distance(next, target);

        if (d < best_distance && turn != -direction && (field[next] <= CRUMB || next == target)) {
            best = turn;
            best_distance = d;
        }
    }
    return best;
}

/* Runs the demo until the column stops or a key. The key stays in the UART buffer. */
static void play_demo(void)
{
    text_at(21, 54, INVERSE, " DEMO - press a key ");
    do {
        /* A pass takes less time than in play, so there are 1.5 times as many. */
        int passes = delay + (delay >> 1);

        direction = demo_direction();
        for (int ticks = 0; ticks < passes; ticks++) {
            if (UART_STATUS & 1) {
                /* The time until the key gives the seed of the game. */
                while (ticks--) {
                    next_random();
                }
                return;
            }
        }
    } while (step());
}

static void start_game(void)
{
    head = 0;
    tail = 1;
    length = 0;
    score = 0;
    leaves = 0;
    pits = 0;
    delay = DELAY_START;
    put_str(ESC "[0m" ESC "[2J" ESC "[?25l");
    draw_frame();
    draw_panel();
    init_field();
    draw_cell(NEST_POS, GREEN, "/\\");
    enter_nest();
    drop_crumb();
}

int main(void)
{
    do {
        start_game();
        play_demo();
    } while (!(UART_STATUS & 1));
    start_game();
    play();
    text_at(12, 20, INVERSE, " GAME OVER ");
    text_at(ROWS + 3, 1, PLAIN, ESC "[?25h");
    putchar('\n');
    return 0;
}
