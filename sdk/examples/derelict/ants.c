/**
 * @file ants.c
 * @brief The ants, who trade help for sugar.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#include "ants.h"

#include "layouts.h"
#include "miercomputer.h"
#include "room.h"
#include "screen.h"
#include "ship.h"

int sugar;

void add_sugar(int cubes)
{
    sugar += cubes;
    draw_sugar(sugar);
}

/* Tells about a room that the player did not enter. Returns 0 when there is none. Nothing is hidden
   in a corridor. */
static int scout(void)
{
    int pos = random_byte();

    for (int i = SHIP_SIZE; i; i--) {
        struct room_t *room = &rooms[pos];

        if (room->state == SEEN && !IS_CORRIDOR(pos) && !(room->looks & SCOUTED)) {
            room->looks |= SCOUTED;
            draw_message("The ants were in ");
            put_position(pos);
            put_str(", ");
            put_str(layout_names[room->layout]);
            if (room->thing) {
                put_str(". Something is hidden there!");
            } else if (room->looks & (3 << SUGAR_SHIFT)) {
                put_str(". They smell sugar there.");
            } else {
                put_str(". Nothing is hidden there.");
            }
            return 1;
        }
        pos = (pos + 1) & (SHIP_SIZE - 1);
    }
    return 0;
}

/* Opens the blocked door of the room, or else one that the player knows. Returns 0 when there is
   none. */
static int open_blocked_door(int pos)
{
    int door = BLOCKED + rooms[pos].block;

    if (!rooms[pos].block) {
        for (pos = 0; rooms[pos].state != KNOWN || !rooms[pos].block; pos++) {
            if (pos == SHIP_SIZE - 1) {
                return 0;
            }
        }
    } else {
        for (int cell = 0; cell < CELL(ROOM_ROWS, 0); cell++) {
            if (cells[cell] == door) {
                cells[cell] = DOOR;
                draw_cell(cell);
            }
        }
    }
    rooms[pos].block = 0;
    draw_message("60000 small bites later, the blocked door is open in ");
    put_position(pos);
    putchar('.');
    return 1;
}

/* Tells the position of the unique room of the deck. Returns 0 when the player was there. */
static int find_unique_room(int deck)
{
    for (int pos = deck << 6; DECK(pos) == deck; pos++) {
        struct room_t *room = &rooms[pos];

        if (IS_UNIQUE(room->layout) && room->state != KNOWN) {
            room->state = SEEN;
            room->looks |= SCOUTED;
            draw_message("The ants draw a map in the sugar. The secret room of this deck is ");
            put_position(pos);
            putchar('.');
            return 1;
        }
    }
    return 0;
}

void trade(int pos, int price)
{
    int done;

    if (sugar < price) {
        draw_message("The ants count your sugar. It is not enough.");
        return;
    }
    if (price == 1) {
        done = scout();
    } else if (price == 2) {
        done = open_blocked_door(pos);
    } else {
        done = find_unique_room(DECK(pos));
    }
    if (done) {
        add_sugar(-price);
    } else {
        draw_message("The ants cannot help with that now. You keep your sugar.");
    }
}
