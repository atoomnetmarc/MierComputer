/**
 * @file ship.h
 * @brief The ship: at most 8 x 8 x 4 rooms.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef SHIP_H
#define SHIP_H

/* A position is an index in rooms[]: the deck in bits 7-6, y in bits 5-3, x in bits 2-0. */
#define SHIP_SIZE   256
#define DECK(pos)   ((pos) >> 6)
#define SHIP_Y(pos) (((pos) >> 3) & 7)
#define SHIP_X(pos) ((pos) & 7)

/* The corridors are at the odd x and y of each deck. A shaft with ladders connects the corridors
   above each other. There are no other ladders. */
#define IS_CORRIDOR(pos) (((pos) & 9) == 9)

/* The escape pod is west of the start. */
#define START ((1 << 6) + (4 << 3) + 3)
#define POD   (START - 1)

enum direction { NORTH, EAST, SOUTH, WEST, UP, DOWN, DIRECTIONS };

/* A blocked door has the number of the tool that opens it. The part behind it is PARTS higher. */
enum thing { NOTHING, KEYCARD, FUSE, CUTTER, FUEL_CELL, NAV_CHIP, OXYGEN_TANK, THINGS };
#define KINDS 3
#define PARTS 3

/* The items of the crew are things too. They come after the tools and the parts. */
#define ITEMS      8
#define FIRST_ITEM THINGS
#define ALL_THINGS (FIRST_ITEM + ITEMS)

/* States of a thing of the player. 0 is not found. */
#define CARRIED   1
#define INSTALLED 2 /* A part in the pod. */
#define READ      2 /* An item that a terminal read. */

/* States of a room for the player. */
#define UNSEEN 0
#define SEEN   1 /* The player knows that it is there. */
#define VAULT  2 /* The same, but only a blocked door goes to it. */
#define KNOWN  3 /* The player was there. */

/* Bits of looks. */
#define FLIP_ROWS   1
#define FLIP_COLS   2
#define SCOUTED     4 /* The ants told about the room. */
#define HAS_ANTS    8
#define SUGAR_SHIFT 4 /* Bits 5-4: the container with sugar, or 0. */
#define USED        64
#define IS_VAULT    128

/* 8 bytes, so that an index needs only shifts. */
struct room_t {
    unsigned char state;
    unsigned char exits;     /* Bit n: a door in direction n. 0: there is no room. */
    unsigned char block;     /* The tool for the blocked door, or 0. */
    unsigned char block_dir; /* The direction of the blocked door. */
    unsigned char layout;
    unsigned char looks;
    unsigned char thing;    /* The thing in the room, or NOTHING. */
    unsigned char searched; /* Bit n: container n is empty. Bits 7-6: the container of the thing. */
};

extern struct room_t rooms[SHIP_SIZE];
extern int discovered; /* Rooms that the player found. */
extern int pads[2];    /* The rooms with a transporter platform. */
extern int dark_deck;  /* The deck without light, or -1. */
extern int lantern;    /* The room with the lantern, or -1 when the player has it. */

/* Returns a random number from 0 to 255. */
int random_byte(void);
/* Makes the ship. The same number, 0 - 0xFFFF, always gives the same ship.
   Writes dots at the cursor. */
void make_ship(int number);
int is_pad(int pos);
/* Returns the position in the direction, or -1 outside the ship. */
int neighbour(int pos, int direction);
/* The player enters the room and sees its doors. */
void visit(int pos);
/* The player knows of each room in the ship. */
void scan_ship(void);

#endif /* SHIP_H */
