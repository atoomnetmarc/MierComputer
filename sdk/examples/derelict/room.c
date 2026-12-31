/**
 * @file room.c
 * @brief The cells of the room of the player.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#include "room.h"

#include "layouts.h"
#include "ship.h"

unsigned char cells[CELL(ROOM_ROWS, 0)];

/* The cells of the doors and the ladders, in the order of the directions. */
static const unsigned short exit_cells[] = {
    CELL(0, MID_COL),
    CELL(MID_ROW, ROOM_COLS - 1),
    CELL(ROOM_ROWS - 1, MID_COL),
    CELL(MID_ROW, 0),
    UP_CELL,
    DOWN_CELL,
};

static void fill(int first, int rows, int cols, int content)
{
    for (; rows; rows--) {
        unsigned char *to = &cells[first];

        for (int c = cols; c; c--) {
            *to++ = content;
        }
        first += CELL(1, 0);
    }
}

/* Makes a path of 3 cells wide from the shaft to each door. */
static void load_corridor(int exits)
{
    fill(CELL(0, 0), ROOM_ROWS, ROOM_COLS, WALL);
    fill(CELL(MID_ROW - 2, MID_COL - 3), 5, 7, FLOOR);
    if (exits & (1 << NORTH)) {
        fill(CELL(1, MID_COL - 1), MID_ROW - 3, 3, FLOOR);
    }
    if (exits & (1 << EAST)) {
        fill(CELL(MID_ROW - 1, MID_COL + 4), 3, MID_COL - 4, FLOOR);
    }
    if (exits & (1 << SOUTH)) {
        fill(CELL(MID_ROW + 3, MID_COL - 1), MID_ROW - 3, 3, FLOOR);
    }
    if (exits & (1 << WEST)) {
        fill(CELL(MID_ROW - 1, 1), 3, MID_COL - 4, FLOOR);
    }
    /* A shaft of pipes. The ladders replace the outer 2. */
    fill(UP_CELL, 1, 3, 'k');
    cells[CELL(MID_ROW - 2, MID_COL - 3)] = 'b';
}

static void load_layout(const struct room_t *room)
{
    const char *from = layouts[room->layout];
    int first = CELL(1, 1);
    int row_step = CELL(1, 0);
    int col_step = 1;

    if (room->looks & FLIP_ROWS) {
        first = CELL(LAYOUT_ROWS, 1);
        row_step = -row_step;
    }
    if (room->looks & FLIP_COLS) {
        first += LAYOUT_COLS - 1;
        col_step = -1;
    }
    fill(CELL(0, 0), 1, ROOM_COLS, WALL);
    fill(CELL(1, 0), LAYOUT_ROWS, 1, WALL);
    fill(CELL(1, ROOM_COLS - 1), LAYOUT_ROWS, 1, WALL);
    fill(CELL(ROOM_ROWS - 1, 0), 1, ROOM_COLS, WALL);
    for (int r = 0; r < LAYOUT_ROWS; r++) {
        unsigned char *to = &cells[first];

        for (int c = 0; c < LAYOUT_COLS; c++) {
            int cell = *from++;

            if (cell >= '1' && cell <= '4' && (room->searched & (1 << (cell - '0')))) {
                cell = EMPTY;
            }
            *to = cell;
            to += col_step;
        }
        first += row_step;
    }
}

void load_room(int pos)
{
    const struct room_t *room = &rooms[pos];

    if (room->layout == LAYOUT_CORRIDOR) {
        load_corridor(room->exits);
    } else {
        load_layout(room);
    }
    for (int direction = 0; direction < DIRECTIONS; direction++) {
        if (room->exits & (1 << direction)) {
            cells[exit_cells[direction]] = DOOR;
        }
    }
    if (cells[UP_CELL] == DOOR) {
        cells[UP_CELL] = LADDER;
    }
    if (cells[DOWN_CELL] == DOOR) {
        cells[DOWN_CELL] = HATCH;
    }
    if (room->block) {
        cells[exit_cells[room->block_dir]] = BLOCKED + room->block;
    }
    if (is_pad(pos)) {
        cells[PAD_CELL] = PAD;
    } else if (room->looks & HAS_ANTS) {
        cells[PAD_CELL] = ANTS;
    }
    if (pos == lantern) {
        cells[LANTERN_CELL] = LANTERN;
    }
}

int arrival_cell(int direction)
{
    switch (direction) {
        case NORTH:
            return CELL(ROOM_ROWS - 2, MID_COL);
        case EAST:
            return CELL(MID_ROW, 1);
        case SOUTH:
            return CELL(1, MID_COL);
        case WEST:
            return CELL(MID_ROW, ROOM_COLS - 2);
        case UP:
            return DOWN_CELL;
        default:
            return UP_CELL;
    }
}
