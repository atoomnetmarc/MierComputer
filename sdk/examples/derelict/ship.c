/**
 * @file ship.c
 * @brief Makes the rooms of the ship.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#include "ship.h"

#include "layouts.h"
#include "miercomputer.h"

/* Rooms to make before the first blocked door, tool and transporter platform, and between two of
   the same sort. The rooms near the start come first. */
#define FIRST_BLOCK    2
#define FIRST_TOOL     4
#define FIRST_PAD      5
#define INTERVAL_SHIFT 1 /* 2 rooms. */
#define MIN_ROOMS      24

/* The first MIN_ROOMS rooms give 4 dots. The last dot: the ship is ready. */
#define DOT_ROOMS (MIN_ROOMS / 4)

/* Items 0 to 3 are in the unique rooms of deck A to D. The others are in other rooms. */
#define DECKS       4
#define ALL_DECKS   ((1 << DECKS) - 1)
#define OTHER_ITEMS (ITEMS - DECKS)

struct room_t rooms[SHIP_SIZE];
int discovered;
int pads[2];
int dark_deck;
int lantern;

static unsigned short seed = 1;

/* While make_ship runs, a room with the state SEEN is in the queue, and a room with the state KNOWN
   is ready. */
static unsigned char queue[SHIP_SIZE];
static int queue_first;
static int queue_end;
static int made;
static int blocks;
static int tools;
static int unique_rooms; /* Bit n: deck n has its unique room. */
static int other_items;
static int pads_made;
static int stations; /* Bit n: deck n has its station. */
static int first_block;
static int first_tool;
static int first_item;

/* A table, because a shift by a variable is slow. */
static const unsigned char door_bits[] = {1, 2, 4, 8, 16, 32};

/* The kinds in turn, from one of the first 3. */
static const unsigned char kinds[] = {KEYCARD, FUSE, CUTTER, KEYCARD, FUSE};

/* The first room of each deck. */
static const unsigned char station_layouts[] = {LAYOUT_SENSORS, LAYOUT_GARDEN, LAYOUT_STORAGE,
                                                LAYOUT_GENERATORS};

/* Xorshift with 16 bits. It visits all numbers except 0. */
int random_byte(void)
{
    seed ^= seed << 7;
    seed ^= seed >> 9;
    seed ^= seed << 8;
    return seed & 0xFF;
}

static int random_kind(void)
{
    int n = random_byte() & 3;

    return n == 3 ? 0 : n;
}

static int opposite(int direction) { return direction < UP ? direction ^ 2 : direction ^ 1; }

int neighbour(int pos, int direction)
{
    switch (direction) {
        case NORTH:
            return SHIP_Y(pos) > 0 ? pos - 8 : -1;
        case EAST:
            return SHIP_X(pos) < 7 ? pos + 1 : -1;
        case SOUTH:
            return SHIP_Y(pos) < 7 ? pos + 8 : -1;
        case WEST:
            return SHIP_X(pos) > 0 ? pos - 1 : -1;
        case UP:
            return DECK(pos) > 0 ? pos - 64 : -1;
        default:
            return DECK(pos) < 3 ? pos + 64 : -1;
    }
}

int is_pad(int pos) { return pads[0] == pos || pads[1] == pos; }

static int is_complete(void)
{
    return blocks == KINDS && tools == KINDS && unique_rooms == ALL_DECKS &&
           other_items == OTHER_ITEMS && pads_made == 2;
}

/* Makes a door to a room that is not ready, and puts that room in the queue. */
static void add_exit(int pos, int direction)
{
    int next = neighbour(pos, direction);

    rooms[pos].exits |= door_bits[direction];
    if (rooms[next].state == UNSEEN) {
        rooms[next].state = SEEN;
        queue[queue_end++] = next;
    }
}

/* Hides the thing in container 1, 2 or 3. */
static void hide(struct room_t *room, int thing)
{
    room->thing = thing;
    room->searched = (random_kind() + 1) << 6;
}

/* Blocks a new door. The room behind it gets no other doors, and hides a part. */
static void add_vault(int pos, int next_pos, int direction)
{
    struct room_t *room = &rooms[pos];
    struct room_t *next = &rooms[next_pos];
    int kind = kinds[first_block + blocks];

    room->exits |= door_bits[direction];
    room->block = kind;
    room->block_dir = direction;
    next->state = VAULT;
    next->exits = door_bits[opposite(direction)];
    next->layout = (DECK(next_pos) << 2) + (random_byte() & 3);
    next->looks = (random_byte() & (FLIP_ROWS | FLIP_COLS)) | IS_VAULT;
    hide(next, kind + PARTS);
    blocks++;
}

static void add_exits(int pos)
{
    struct room_t *room = &rooms[pos];

    for (int direction = 0; direction < DIRECTIONS; direction++) {
        int next_pos = neighbour(pos, direction);
        struct room_t *next;

        if (next_pos < 0 || (direction >= UP && !IS_CORRIDOR(pos))) {
            continue;
        }
        next = &rooms[next_pos];
        if (next->state == VAULT) {
            continue;
        }
        if (next->state == KNOWN) {
            if (next->exits & door_bits[opposite(direction)]) {
                room->exits |= door_bits[direction];
            }
            continue;
        }
        if (direction < UP && (random_byte() & 1)) {
            continue;
        }
        if (next->state == UNSEEN && !IS_CORRIDOR(next_pos) && !room->block && blocks < KINDS &&
            made >= FIRST_BLOCK + (blocks << INTERVAL_SHIFT)) {
            add_vault(pos, next_pos, direction);
        } else {
            add_exit(pos, direction);
        }
    }
}

/* Makes a door from a room that is ready to a new room. */
static void force_exit(void)
{
    for (int pos = 0; pos < SHIP_SIZE; pos++) {
        if (rooms[pos].state != KNOWN || pos == POD) {
            continue;
        }
        for (int direction = 0; direction < UP; direction++) {
            int next = neighbour(pos, direction);

            if (next >= 0 && rooms[next].state == UNSEEN) {
                add_exit(pos, direction);
                return;
            }
        }
    }
}

/* Gives the room its layout, and a thing when it is time for one. */
static void furnish(int pos)
{
    struct room_t *room = &rooms[pos];
    int deck = DECK(pos);
    int sugar;

    room->layout = (deck << 2) + (random_byte() & 3);
    room->looks = random_byte() & (FLIP_ROWS | FLIP_COLS);
    if (!(stations & (1 << deck))) {
        stations |= 1 << deck;
        room->layout = station_layouts[deck];
        if (deck == dark_deck) {
            lantern = pos;
        }
    } else if (!(unique_rooms & (1 << deck)) && (random_byte() & 3)) {
        unique_rooms |= 1 << deck;
        room->layout = LAYOUT_UNIQUE + deck;
        hide(room, FIRST_ITEM + deck);
        return;
    }
    if (tools < KINDS && made >= FIRST_TOOL + (tools << INTERVAL_SHIFT)) {
        hide(room, kinds[first_tool + tools]);
        tools++;
    } else if (other_items < OTHER_ITEMS && (random_byte() & 1)) {
        hide(room, FIRST_ITEM + DECKS + ((first_item + other_items) & 3));
        other_items++;
    }
    if (pads_made < 2 && made >= FIRST_PAD + (pads_made << INTERVAL_SHIFT) &&
        (!pads_made || DECK(pads[0]) != deck) && (random_byte() & 1)) {
        pads[pads_made++] = pos;
    } else if (!(random_byte() & 3)) {
        room->looks |= HAS_ANTS;
    }
    sugar = random_byte() & 3;
    if (sugar && sugar != room->searched >> 6 && (random_byte() & 1)) {
        room->looks |= sugar << SUGAR_SHIFT;
    }
}

/* Removes the doors to the rooms that are still in the queue. */
static void close_doors(void)
{
    while (queue_first < queue_end) {
        int pos = queue[queue_first++];

        for (int direction = 0; direction < DIRECTIONS; direction++) {
            int next = neighbour(pos, direction);

            if (next >= 0) {
                rooms[next].exits &= ~door_bits[opposite(direction)];
            }
        }
    }
}

/* The player knows that the room is there. */
static void see(int pos)
{
    struct room_t *room = &rooms[pos];

    if (room->state == UNSEEN) {
        room->state = room->looks & IS_VAULT ? VAULT : SEEN;
    }
}

static void see_neighbours(int pos)
{
    for (int direction = 0; direction < DIRECTIONS; direction++) {
        if (rooms[pos].exits & door_bits[direction]) {
            see(neighbour(pos, direction));
        }
    }
}

void make_ship(int number)
{
    /* The random numbers do not leave 0. */
    seed = number ? number : 1;
    pads[0] = -1;
    pads[1] = -1;
    dark_deck = random_byte() & 2;
    first_block = random_kind();
    first_tool = random_kind();
    first_item = random_byte();
    rooms[POD].state = KNOWN;
    rooms[POD].exits = 1 << EAST;
    rooms[POD].layout = LAYOUT_POD;
    rooms[START].state = KNOWN;
    rooms[START].exits = 1 << WEST;
    rooms[START].layout = LAYOUT_CRYO;
    rooms[START].looks = HAS_ANTS | (1 << SUGAR_SHIFT);
    add_exit(START, NORTH);
    add_exit(START, EAST);
    add_exit(START, SOUTH);
    while (queue_first < queue_end && (made < MIN_ROOMS || !is_complete())) {
        int pos = queue[queue_first++];

        rooms[pos].state = KNOWN;
        made++;
        if (made <= MIN_ROOMS && made % DOT_ROOMS == 0) {
            putchar('.');
        }
        add_exits(pos);
        if (IS_CORRIDOR(pos)) {
            rooms[pos].layout = LAYOUT_CORRIDOR;
        } else {
            furnish(pos);
        }
        if (queue_first == queue_end && !is_complete()) {
            force_exit();
        }
    }
    putchar('.');
    close_doors();
    for (struct room_t *room = rooms; room < &rooms[SHIP_SIZE]; room++) {
        room->state = UNSEEN;
    }
    rooms[POD].state = KNOWN;
    rooms[START].state = KNOWN;
    see_neighbours(START);
}

void visit(int pos)
{
    if (rooms[pos].state != KNOWN) {
        rooms[pos].state = KNOWN;
        discovered++;
        see_neighbours(pos);
    }
}

void scan_ship(void)
{
    for (int pos = 0; pos < SHIP_SIZE; pos++) {
        if (rooms[pos].exits) {
            see(pos);
        }
    }
}
