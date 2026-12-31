/**
 * @file map.c
 * @brief The map of the rooms that the player knows.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#include "map.h"

#include "layouts.h"
#include "miercomputer.h"
#include "screen.h"
#include "ship.h"

#define MAP_ROW    23
#define FIRST_COL  3
#define LEGEND_ROW 34
#define COUNT_ROW  37

/* The bit of shown[] for the room of the player. */
#define HERE 0x80

static const unsigned char deck_cols[] = {FIRST_COL, FIRST_COL + 24, FIRST_COL + 48,
                                          FIRST_COL + 72};

/* The map on the screen: the result of map_cell for each room, or 0. */
static unsigned short shown[SHIP_SIZE];

/* The second character of a room: the tool for its blocked door. */
static const char tool_marks[] = {[NOTHING] = ' ', [KEYCARD] = 'k', [FUSE] = 'f', [CUTTER] = 'c'};

/* Returns the first character of a room that is seen. */
static int room_mark(int pos)
{
    switch (rooms[pos].state) {
        case SEEN:
            return rooms[pos].looks & SCOUTED && IS_UNIQUE(rooms[pos].layout) ? '*' : '+';
        case VAULT:
            return 'V';
        default:
            break;
    }
    if (pos == POD) {
        return 'P';
    }
    if (is_pad(pos)) {
        return 'T';
    }
    if (IS_UNIQUE(rooms[pos].layout)) {
        return '*';
    }
    return IS_CORRIDOR(pos) ? '#' : 'o';
}

/* Returns the 2 characters of a room, plus HERE for the room of the player. */
static int map_cell(int pos, int player_pos)
{
    return room_mark(pos) | (tool_marks[rooms[pos].block] << 8) | (pos == player_pos ? HERE : 0);
}

/* Draws a deck with no rooms. */
static void draw_deck(int deck)
{
    int col = deck_cols[deck];

    text_at(MAP_ROW, col, BOLD + WHITE, "Deck ");
    putchar('A' + deck);
    for (int row = 0; row < 8; row++) {
        text_at(MAP_ROW + 1 + row, col, BOLD + BLACK, "");
        putchar('8' - row);
        put_str(" . . . . . . . .");
    }
    text_at(MAP_ROW + 9, col + 2, BOLD + BLACK, "1 2 3 4 5 6 7 8");
}

void update_map(int pos, int steps)
{
    for (const struct room_t *room = rooms; room < &rooms[SHIP_SIZE]; room++) {
        int room_pos;
        int cell;

        /* Most rooms are not seen. This test skips them fast. */
        if (room->state == UNSEEN) {
            continue;
        }
        room_pos = room - rooms;
        cell = map_cell(room_pos, pos);
        if (cell == shown[room_pos]) {
            continue;
        }
        shown[room_pos] = cell;
        text_at(MAP_ROW + 1 + SHIP_Y(room_pos),
                deck_cols[DECK(room_pos)] + 2 + (SHIP_X(room_pos) << 1),
                cell & HERE ? ON_COLOR + WHITE : BOLD + WHITE, "");
        putchar(cell & 0x7F);
        set_style(BOLD + YELLOW);
        putchar(cell >> 8);
    }
    text_at(COUNT_ROW, FIRST_COL, WHITE, "Rooms discovered: ");
    put_int(discovered);
    put_str("  Steps: ");
    put_int(steps);
}

void draw_map(int pos, int steps)
{
    draw_title(" MAP ", "The rooms where you were, and the doors that you know.");
    for (int deck = 0; deck < 4; deck++) {
        draw_deck(deck);
    }
    text_at(
        LEGEND_ROW, FIRST_COL, WHITE,
        "o room  # corridor  T transporter  P escape pod  + not visited  V behind a blocked door");
    text_at(LEGEND_ROW + 1, FIRST_COL, WHITE,
            "A blocked door in the room needs a tool: k keycard  f fuse  c cutter    * ???");
    for (unsigned short *cell = shown; cell < &shown[SHIP_SIZE]; cell++) {
        *cell = 0;
    }
    update_map(pos, steps);
}
