/**
 * @file layouts.h
 * @brief Names and layouts of the rooms.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef LAYOUTS_H
#define LAYOUTS_H

/* The floor of a room. The walls are around it. */
#define LAYOUT_ROWS 13
#define LAYOUT_COLS 23

/* Each deck has 4 layouts, from 4 * deck. */
#define LAYOUT_SENSORS    2
#define LAYOUT_GARDEN     7
#define LAYOUT_STORAGE    8
#define LAYOUT_GENERATORS 15
#define LAYOUT_CRYO       16
#define LAYOUT_POD        17
#define LAYOUT_UNIQUE     18 /* The first of 4, one for each deck. */
#define LAYOUT_CORRIDOR   22 /* Only a name: room.c makes the cells. */

/* A unique room is in the ship at most once, and always hides an item of the crew. */
#define IS_UNIQUE(layout) ((layout) >= LAYOUT_UNIQUE && (layout) < LAYOUT_CORRIDOR)

extern const char *const layout_names[];

/* The cells of each layout, row after row: '.' is floor, a digit is a container and a letter is
   furniture of screen.c. Each layout of a deck and of a unique room has the containers 1, 2 and 3.
   These cells are floor in all layouts, also when the rows or the columns are flipped: the cells at
   the 4 doors, and the cell of the platform (room.c). */
extern const char *const layouts[];

#endif /* LAYOUTS_H */
