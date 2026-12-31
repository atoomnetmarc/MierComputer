/**
 * @file handbook.h
 * @brief The names and descriptions of the symbols.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef HANDBOOK_H
#define HANDBOOK_H

/* Draws the list of symbols below the room. */
void draw_handbook(void);
/* Returns the description of a cell content, or 0 when there is none. */
const char *describe(int content);

#endif /* HANDBOOK_H */
