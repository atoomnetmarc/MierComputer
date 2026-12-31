/**
 * @file demo.c
 * @brief The demo, which plays the game without a player.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#include "demo.h"

#include "field.h"
#include "random.h"

/* The styles of play. AVERAGE looks at holes, height and full rows. SLOPPY does the same with a
   random error. LARRY keeps the last column free for a Lanky Larry that fills 4 rows, and looks at
   the next block. */
enum { AVERAGE, SLOPPY, LARRY, STYLES };

static const char *const names[STYLES] = {"Average Ant", "Sloppy Stacker", "Larry Lover"};

/* Passes of the wait in each step of the search, so that a player can follow the demo. The search
   of LARRY takes this time itself. */
#define SEARCH_WAIT 7000

/* A row of the field has bit c for column c. */
#define FULL_ROW   0x3FF
#define FREE_COL   0x200 /* The column that LARRY keeps free. */
#define NO_PLACE   0x7FFF
#define FULL_BONUS 1000 /* For LARRY, 4 full rows are better than all other places. */
#define FREE_COST  32   /* The cost for LARRY of a block in the free column. */
#define KEEP       4    /* LARRY looks at the next block for this number of places. */

struct rows_t {
    unsigned short r[ROWS]; /* Bit c is column c. */
};

struct place_t {
    int cost;
    int move_cost; /* The part of the cost that is not from the rows. */
    int turns;     /* The quarter turns and the column of the box. */
    int col;
    struct rows_t rows; /* The field with the block, without the full rows. */
};

static int style;
static int next_kind;
/* LARRY uses the free column while the stack is high or has holes. */
static int repair;

/* The search has 5 steps, so that the block falls in the meantime: step 0 reads the field, and
   steps 1 - 4 each try one turn of the block. */
static int step;
static struct rows_t rows;
static int cells[CELLS][2];         /* The cells of the turn to try. */
static int top[COLS];               /* The highest cell of each column. */
static struct place_t places[KEEP]; /* The best places. Only LARRY uses more than the first. */
static struct place_t *target;
static int turns_left;

/* The number of bits that are 1. */
static unsigned char ones[(FULL_ROW + 1) << 1];

const char *demo_new_game(void)
{
    /* The second half of a table with a power of 2 numbers has one more bit than the first half. */
    for (int half = 1; half <= FULL_ROW + 1; half <<= 1) {
        for (int i = 0; i < half; i++) {
            ones[half + i] = ones[i] + 1;
        }
    }
    do {
        next_random();
        style = next_random() & 3;
    } while (style >= STYLES);
    repair = 0;
    return names[style];
}

void demo_start(int next)
{
    next_kind = next;
    step = 0;
}

static void read_top(const unsigned short *from)
{
    int bit = 1;

    for (int c = 0; c < COLS; c++) {
        int r = 0;

        while (r < ROWS && !(from[r] & bit)) {
            r++;
        }
        top[c] = r;
        bit <<= 1;
    }
}

static void read_field(void)
{
    int covered = 0;
    int holes = 0;

    for (int r = 0; r < ROWS; r++) {
        int row = 0;

        for (int c = COLS - 1; c >= 0; c--) {
            row <<= 1;
            if (field[r][c]) {
                row++;
            }
        }
        rows.r[r] = row;
        holes |= covered & ~row;
        covered |= row;
    }
    /* The repair of a high stack goes on until the stack is 4 rows lower. */
    repair = holes || rows.r[9] || (repair && rows.r[13]);
    read_top(rows.r);
    for (int i = 0; i < CELLS; i++) {
        cells[i][0] = falling.cells[i][0];
        cells[i][1] = falling.cells[i][1];
    }
    for (int i = 0; i < KEEP; i++) {
        places[i].cost = NO_PLACE;
    }
}

/* Removes the full rows, and returns their number. */
static int remove_full(unsigned short *from)
{
    int to = ROWS - 1;
    int full;

    for (int r = ROWS - 1; r >= 0; r--) {
        if (from[r] != FULL_ROW) {
            from[to--] = from[r];
        }
    }
    full = to + 1;
    while (to >= 0) {
        from[to--] = 0;
    }
    return full;
}

/* Returns the cost of the rows: the holes, and for LARRY also the wells, which are cells between
   two higher columns, and the changes between a filled and an empty cell. */
static int rows_cost(const unsigned short *from)
{
    int inside = style == LARRY && !repair ? FREE_COL - 1 : FULL_ROW;
    int covered = 0;
    int above = 0;
    int holes = 0;
    int wells = 0;
    int row_changes = 0;
    int col_changes = 0;
    const unsigned short *end = from + ROWS;

    while (!*from) {
        from++;
    }
    for (; from < end; from++) {
        int row = *from & inside;

        holes += ones[covered & ~row];
        covered |= row;
        if (style == LARRY) {
            int walls = (row << 1) | 1 | ((inside + 1) << 1); /* The row between two walls. */
            int well = walls & (walls >> 2) & inside & ~covered;

            /* A deep well counts more: each cell counts again for each well cell above it. */
            for (const unsigned short *below = from; well && below < end; below++) {
                well &= ~*below;
                wells += ones[well];
            }
            if (row) {
                row_changes += ones[(walls ^ (walls >> 1)) & ((inside << 1) | 1)];
            }
            col_changes += ones[row ^ above];
            above = row;
        }
    }
    if (style != LARRY) {
        return holes;
    }
    col_changes += ones[~above & inside]; /* The floor. */
    return (holes << 4) + (wells << 1) + (row_changes << 1) + (col_changes << 3);
}

/* Returns the cost of a block with its highest cell in row r. */
static int move_cost(int r, int full, int in_free_col)
{
    int height = ROWS - r;

    if (style != LARRY) {
        return height - (full << 2) + (style == SLOPPY ? next_random() & 3 : 0);
    }
    if (full == 4) {
        return (height << 2) - FULL_BONUS;
    }
    return (height << 2) + (in_free_col && !repair ? FREE_COST : 0);
}

/* Tries cells, the block after the given quarter turns, in each column of the rows from. Keeps the
   places with the lowest cost in best[0] - best[keep - 1]. */
static void try_turn(const struct rows_t *from, int turns, struct place_t *best, int keep)
{
    static struct place_t place;
    static const unsigned char bits[BOX] = {1, 2, 4, 8};
    int bottom[BOX] = {-1, -1, -1, -1}; /* The lowest cell in each column of the box. */
    int box[BOX] = {0, 0, 0, 0};        /* The rows of the box. */
    int first = 0; /* The first and last column, and the first row with a cell. */
    int last = BOX - 1;
    int peak = 0;

    for (int i = 0; i < CELLS; i++) {
        int r = cells[i][0];
        int c = cells[i][1];

        box[r] |= bits[c];
        if (r > bottom[c]) {
            bottom[c] = r;
        }
    }
    while (bottom[first] < 0) {
        first++;
        for (int i = 0; i < BOX; i++) {
            box[i] >>= 1;
        }
    }
    while (bottom[last] < 0) {
        last--;
    }
    while (!box[peak]) {
        peak++;
    }
    place.turns = turns;
    for (int k = -first; k + last < COLS; k++) {
        struct place_t *worst = best;
        int r = ROWS;
        int full = 0;

        for (int c = first; c <= last; c++) {
            int limit = top[k + c] - 1 - bottom[c];

            if (limit < r) {
                r = limit;
            }
        }
        if (r + peak >= 0) {
            place.rows = *from;
            for (int i = peak; i < BOX && box[i]; i++) {
                place.rows.r[r + i] |= box[i];
                full |= place.rows.r[r + i] == FULL_ROW;
            }
            if (full) {
                full = remove_full(place.rows.r);
            }
            place.col = k;
            place.move_cost = move_cost(r + peak, full, k + last == COLS - 1);
            place.cost = place.move_cost + rows_cost(place.rows.r);
            for (int i = 1; i < keep; i++) {
                if (best[i].cost > worst->cost) {
                    worst = &best[i];
                }
            }
            if (place.cost < worst->cost) {
                *worst = place;
            }
        }
        for (int i = 0; i < BOX; i++) {
            box[i] <<= 1;
        }
    }
}

/* Replaces the cost of the rows of a place by the lowest cost of the next block on these rows. */
static void look_ahead(struct place_t *place)
{
    static struct place_t next;

    next.cost = NO_PLACE;
    read_top(place->rows.r);
    for (int i = 0; i < CELLS; i++) {
        cells[i][0] = shapes[next_kind].cells[i][0];
        cells[i][1] = shapes[next_kind].cells[i][1];
    }
    for (int turns = 0; turns < shapes[next_kind].turns; turns++) {
        try_turn(&place->rows, turns, &next, 1);
        turn(cells, next_kind);
    }
    place->cost = place->move_cost + next.cost;
}

static void select_target(void)
{
    target = places;
    if (style == LARRY) {
        for (int i = 0; i < KEEP; i++) {
            if (places[i].cost != NO_PLACE) {
                look_ahead(&places[i]);
            }
            if (places[i].cost < target->cost) {
                target = &places[i];
            }
        }
    }
    turns_left = target->turns;
}

int demo_key(void)
{
    if (step < 5) {
        if (!step) {
            read_field();
        } else if (step <= shapes[falling.kind].turns) {
            try_turn(&rows, step - 1, places, style == LARRY ? KEEP : 1);
            turn(cells, falling.kind);
        }
        if (++step == 5) {
            select_target();
        }
        if (style != LARRY) {
            for (volatile int i = 0; i < SEARCH_WAIT; i++) {
            }
        }
        /* On a high stack the block waits, so that it does not land before the search ends. */
        return rows.r[9] ? 0 : 's';
    }
    if (turns_left) {
        turns_left--;
        return 'w';
    }
    if (falling.col == target->col) {
        return ' ';
    }
    return falling.col < target->col ? 'd' : 'a';
}
