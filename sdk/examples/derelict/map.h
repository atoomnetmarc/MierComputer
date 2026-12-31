/**
 * @file map.h
 * @brief The map of the rooms that the player knows.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef MAP_H
#define MAP_H

/* Draws the map below the room, in the place of the handbook. */
void draw_map(int pos, int steps);
/* Draws only the changes. */
void update_map(int pos, int steps);

#endif /* MAP_H */
