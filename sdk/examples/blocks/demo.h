/**
 * @file demo.h
 * @brief The demo, which plays the game without a player.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef DEMO_H
#define DEMO_H

/* Selects a random style of play for a new game, and returns its name. */
const char *demo_new_game(void);
/* Starts the search of a place for a new block. next is the kind of the block after it. */
void demo_start(int next);
/* Does the next step of the demo, and returns the next key. */
int demo_key(void);

#endif /* DEMO_H */
