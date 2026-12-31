/**
 * @file logbook.h
 * @brief The items of the crew and their secret logs.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef LOGBOOK_H
#define LOGBOOK_H

extern const char *const item_names[];
/* The secret log of each item. A terminal shows it, and the logbook keeps it. */
extern const char *const secret_logs[];

/* Draws the logbook below the room, in the place of the handbook. */
void draw_logbook(const unsigned char *things);
/* Draws only the changes. */
void update_logbook(const unsigned char *things);

#endif /* LOGBOOK_H */
