/**
 * @file room.h
 * @brief The cells of the room of the player.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef ROOM_H
#define ROOM_H

/* The room with its walls. A cell is an index in cells[]: the row in bits 8-5, the column in bits
   4-0. */
#define ROOM_ROWS   15
#define ROOM_COLS   25
#define MID_ROW     7
#define MID_COL     12
#define ROW_SHIFT   5
#define CELL(r, c)  (((r) << ROW_SHIFT) + (c))
#define UP_CELL     CELL(MID_ROW, MID_COL - 1)
#define DOWN_CELL   CELL(MID_ROW, MID_COL + 1)
#define PAD_CELL    CELL(4, 6)
#define CENTER_CELL CELL(MID_ROW, MID_COL)

/* Floor in the first room of the dark deck, near things to light. */
#define LANTERN_CELL CELL(3, 10)

/* Contents of a cell, next to those of layouts.h. */
#define FLOOR   '.'
#define EMPTY   '5' /* A container that the player searched. */
#define WALL    '#'
#define DOOR    'O'
#define BLOCKED 'J' /* Plus the tool that opens the door. */
#define LADDER  'U'
#define HATCH   'D'
#define PAD     'T'
#define ANTS    'V'
#define LANTERN 'R'
#define PLAYER  '@' /* Not in cells[]. */
#define IN_DARK 'S' /* A thing without light. Not in cells[]. */

/* The cells after the last column are 0. */
extern unsigned char cells[CELL(ROOM_ROWS, 0)];

/* Fills cells[] with the known room at the position. */
void load_room(int pos);
/* Returns the cell where the player comes in after a move in the direction. */
int arrival_cell(int direction);

#endif /* ROOM_H */
