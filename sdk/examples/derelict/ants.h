/**
 * @file ants.h
 * @brief The ants, who trade help for sugar.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef ANTS_H
#define ANTS_H

extern int sugar; /* The sugar cubes of the player. */

void add_sugar(int cubes);
/* The ants help the player in the room, for a price of 1, 2 or 3 sugar cubes. */
void trade(int pos, int price);

#endif /* ANTS_H */
