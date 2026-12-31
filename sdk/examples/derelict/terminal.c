/**
 * @file terminal.c
 * @brief The terminals of the ship computer.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#include "terminal.h"

#include "logbook.h"
#include "miercomputer.h"
#include "screen.h"
#include "ship.h"
#include "texts.h"

/* A tip about a room is the tool or the part in it, or one of these. A lower tip is more useful. */
#define NO_TIP       0
#define TIP_DOOR     (THINGS - 1) /* Plus the tool that opens the door. */
#define TIP_ITEM     (THINGS + KINDS)
#define TIP_NEW_ROOM (TIP_ITEM + 1)

/* A terminal that the player used. */
struct terminal_t {
    unsigned short cell;
    unsigned char pos;
    unsigned char tip;
    unsigned char target; /* The position of the room that the tip is about. */
    unsigned char mail;   /* The number of the mail when there is no tip. */
    unsigned char log;    /* The number of the crew log, from 1. 0: no crew log yet. */
};
#define TERMINALS 256

/* The position of the target comes after the text. */
static const char *const tip_texts[] = {
    [KEYCARD] = "CARGO LOG: a keycard is still in ",
    [FUSE] = "CARGO LOG: a fuse is still in ",
    [CUTTER] = "CARGO LOG: a cutter is still in ",
    [FUEL_CELL] = "CARGO LOG: the fuel cell of the pod is in ",
    [NAV_CHIP] = "CARGO LOG: the nav chip of the pod is in ",
    [OXYGEN_TANK] = "CARGO LOG: the oxygen tank of the pod is in ",
    [TIP_DOOR + KEYCARD] = "DOOR LOG: your keycard fits a door in ",
    [TIP_DOOR + FUSE] = "DOOR LOG: your fuse fits a door in ",
    [TIP_DOOR + CUTTER] = "DOOR LOG: your cutter can open a door in ",
    [TIP_ITEM] = "LOST AND FOUND: an item of the crew is still in ",
    [TIP_NEW_ROOM] = "SENSORS: you were never in ",
};

static const char *const crew_logs[] = {
    "1: The ant farm is open. The ants are not in it.",
    "3: Ants in the sugar. The cook calls it a crisis.",
    "6: The ants ate the cables of the doors. Some doors do not open any more.",
    "9: A sandwich walked past me. Nobody believes me.",
    "12: The captain hid three parts of the escape pod. No ant leaves this ship.",
    "15: The main computer is full of ants. It is faster than before.",
    "18: The ants vote in the crew meeting now. We lost, 14 to 60000.",
    "20: A freighter takes us home. No luggage, no pets, no sugar.",
    "21: All aboard. I count 14 people. The list says 15. I never could count.",
    "21: Who checked the cryo chamber? 'Not me', says everybody. Good, that is solved.",
    "22: The crew is gone. It is quiet. We repaired the lights. - The ants",
    "29220: The sleeper is awake. Do not tell them about the sandwich. - The ants",
};
#define CREW_LOGS (sizeof(crew_logs) / sizeof(crew_logs[0]))

static struct terminal_t terminals[TERMINALS];
static int used; /* Terminals in the list. */
/* The last tip about each room, so that no other terminal gives it. */
static unsigned char given[SHIP_SIZE];
static unsigned int last_log; /* The last crew log that a terminal got, from 1. */

/* Returns the best tip about the room, or NO_TIP. */
static int tip_about(const struct room_t *room, const unsigned char *things)
{
    if (room->state == SEEN) {
        return TIP_NEW_ROOM;
    }
    if (room->state != KNOWN) {
        return NO_TIP;
    }
    if (room->thing && room->thing < FIRST_ITEM) {
        return room->thing;
    }
    if (room->block && things[room->block]) {
        return TIP_DOOR + room->block;
    }
    return room->thing ? TIP_ITEM : NO_TIP;
}

/* Finds the best tip in the ship that no terminal gave, from a random room on. */
static void find_tip(struct terminal_t *terminal, const unsigned char *things)
{
    const struct room_t *room = &rooms[random_byte()];

    for (int i = SHIP_SIZE; i; i--) {
        /* Most rooms are not seen. This test skips them fast. */
        if (room->state != UNSEEN) {
            int tip = tip_about(room, things);

            if (tip && tip != given[room - rooms] && (!terminal->tip || tip < terminal->tip)) {
                terminal->tip = tip;
                terminal->target = room - rooms;
            }
        }
        room++;
        if (room == &rooms[SHIP_SIZE]) {
            room = rooms;
        }
    }
}

/* Returns the terminal in the cell. Gives it a text when the player did not use it before. */
static struct terminal_t *find_terminal(int pos, int cell, const unsigned char *things)
{
    struct terminal_t *terminal = terminals;

    for (; terminal < &terminals[used]; terminal++) {
        if (terminal->cell == cell && terminal->pos == pos) {
            return terminal;
        }
    }
    if (used == TERMINALS) {
        /* Forget the last one. */
        terminal--;
        terminal->tip = NO_TIP;
        terminal->log = 0;
    } else {
        used++;
    }
    terminal->pos = pos;
    terminal->cell = cell;
    find_tip(terminal, things);
    if (terminal->tip) {
        given[terminal->target] = terminal->tip;
    } else {
        terminal->mail = next_mail();
    }
    return terminal;
}

/* Returns 1 when there is still something to do for the tip. */
static int is_open(const struct terminal_t *terminal)
{
    const struct room_t *room = &rooms[terminal->target];

    if (terminal->tip == TIP_NEW_ROOM) {
        return room->state != KNOWN;
    }
    return terminal->tip > TIP_DOOR && terminal->tip < TIP_ITEM ? room->block : room->thing;
}

/* Returns 1 when there was an item to read. */
static int read_item(unsigned char *things)
{
    for (int item = 0; item < ITEMS; item++) {
        if (things[FIRST_ITEM + item] == CARRIED) {
            things[FIRST_ITEM + item] = READ;
            draw_message(item_names[item]);
            put_str(": ");
            put_str(secret_logs[item]);
            return 1;
        }
    }
    return 0;
}

void use_terminal(int pos, int cell, unsigned char *things)
{
    struct terminal_t *terminal;

    if (read_item(things)) {
        return;
    }
    terminal = find_terminal(pos, cell, things);
    if (!terminal->tip) {
        draw_message(mails[terminal->mail]);
        return;
    }
    if (is_open(terminal)) {
        draw_message(tip_texts[terminal->tip]);
        put_position(terminal->target);
        putchar('.');
        return;
    }
    if (!terminal->log) {
        last_log = last_log == CREW_LOGS ? 1 : last_log + 1;
        terminal->log = last_log;
    }
    draw_message("CREW LOG, day ");
    put_str(crew_logs[terminal->log - 1]);
}
