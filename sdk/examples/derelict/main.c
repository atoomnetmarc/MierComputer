/**
 * @file main.c
 * @brief Derelict: search a ship in space for the parts of its escape pod.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#include "ants.h"
#include "handbook.h"
#include "layouts.h"
#include "logbook.h"
#include "map.h"
#include "miercomputer.h"
#include "room.h"
#include "screen.h"
#include "ship.h"
#include "terminal.h"
#include "texts.h"

static int position; /* The room of the player. */
static int player;   /* The cell of the player. */
static int steps;
static int ship_number;
static int used_key;   /* The walk key that used a thing. It waits for another key. */
static int is_trading; /* The ants wait for an answer. */
static int installed;
static enum { HANDBOOK, MAP, LOGBOOK } view; /* The part below the message. */
static unsigned char things[ALL_THINGS];

/* In the order of the directions. */
static const char walk_keys[] = "wdsa";
static const signed char cell_steps[] = {-CELL(1, 0), 1, CELL(1, 0), -1};

static const char *const found_texts[] = {
    [KEYCARD] = "You find a KEYCARD. It opens locked doors.",
    [FUSE] = "You find a FUSE. It gives power to a dead door.",
    [CUTTER] = "You find a CUTTER. It cuts through jammed doors.",
    [FUEL_CELL] = "You find the FUEL CELL of the escape pod!",
    [NAV_CHIP] = "You find the NAV CHIP of the escape pod!",
    [OXYGEN_TANK] = "You find the OXYGEN TANK of the escape pod!",
};

static const char *const blocked_texts[] = {
    [KEYCARD] = "LOCKED. The card reader blinks red.",
    [FUSE] = "NO POWER. The fuse holder of this door is empty.",
    [CUTTER] = "JAMMED. The metal is bent. You need a cutter.",
};

static const char *const open_texts[] = {
    [KEYCARD] = "Beep. The card reader turns green.",
    [FUSE] = "The door gets power and opens. You keep the fuse.",
    [CUTTER] = "Sparks fly. The door falls out of its frame.",
};

static int key_waiting(void) { return UART_STATUS & 1; }

/* Waits for a key. Only the last key counts, so that the player stops when a key that repeats is
   released. */
static int read_key(void)
{
    int k;

    do {
        k = getchar();
    } while (key_waiting());
    return k;
}

static void flush_keys(void)
{
    while (key_waiting()) {
        getchar();
    }
}

static int other_pad(int pos) { return pads[pads[0] == pos]; }

static void draw_view(void)
{
    switch (view) {
        case MAP:
            draw_map(position, steps);
            break;
        case LOGBOOK:
            draw_logbook(things);
            break;
        default:
            draw_handbook();
            break;
    }
}

/* Draws only the changes. */
static void refresh_view(void)
{
    if (view == MAP) {
        update_map(position, steps);
    } else if (view == LOGBOOK) {
        update_logbook(things);
    }
}

/* Changes to the view, or back to the handbook. */
static void toggle_view(int new_view)
{
    view = view == new_view ? HANDBOOK : new_view;
    draw_view();
}

static int count_things(int first, int end, int state)
{
    int count = 0;

    for (int thing = first; thing < end; thing++) {
        count += things[thing] == state;
    }
    return count;
}

/* Returns the number of secret logs to read when the player has all parts, else 0. */
static int logs_to_read(void)
{
    if (count_things(FUEL_CELL, THINGS, 0)) {
        return 0;
    }
    return ITEMS - count_things(FIRST_ITEM, ALL_THINGS, READ);
}

/* Draws the room at the position with the player in the cell. */
static void enter(int pos, int cell)
{
    const struct room_t *room = &rooms[pos];
    int known = room->state == KNOWN;

    visit(pos);
    position = pos;
    player = cell;
    load_room(pos);
    draw_room(pos);
    draw_player(player);
    if (!known && is_pad(pos)) {
        draw_message(rooms[other_pad(pos)].state == KNOWN
                         ? "A second transporter platform! Both light up."
                         : "A transporter platform! It has no connection.");
    } else if (!known && IS_UNIQUE(room->layout)) {
        draw_message("This room is not on any plan of the ship.");
        if (DECK(pos) == dark_deck) {
            put_str(" It is dark.");
        }
    } else if (!known && room->looks & IS_VAULT) {
        draw_message("Something important must be in here.");
    } else if (DECK(pos) == dark_deck && pos == lantern) {
        draw_message("It is dark, but something in here gives light.");
    } else if (DECK(pos) == dark_deck) {
        draw_message("It is dark. This deck has no power.");
    } else if (pos == POD && logs_to_read()) {
        draw_message("Ants on the dock hold up a tiny sign: 'WAIT! SECRET LOGS TO READ: ");
        put_int(logs_to_read());
        put_str("'.");
    } else {
        draw_message("");
    }
    refresh_view();
    flush_keys();
}

static void search(int cell)
{
    struct room_t *room = &rooms[position];
    int container = cells[cell] - '0';

    room->searched |= 1 << container;
    cells[cell] = EMPTY;
    draw_cell(cell);
    if (room->thing && room->searched >> 6 == container) {
        things[room->thing] = CARRIED;
        if (room->thing < FIRST_ITEM) {
            draw_message(found_texts[room->thing]);
        } else {
            draw_message("You find something personal: ");
            put_str(item_names[room->thing - FIRST_ITEM]);
            put_str(". A terminal can tell you more.");
        }
        draw_bag(things);
        room->thing = NOTHING;
        refresh_view();
    } else if (((room->looks >> SUGAR_SHIFT) & 3) == container) {
        draw_message("You find a sugar cube! Somebody small will like this.");
        add_sugar(1);
    } else {
        draw_message(next_junk());
    }
}

static void open_door(int cell)
{
    int tool = rooms[position].block;

    if (!things[tool]) {
        draw_message(blocked_texts[tool]);
        return;
    }
    rooms[position].block = 0;
    cells[cell] = DOOR;
    draw_cell(cell);
    draw_message(open_texts[tool]);
    refresh_view();
    /* The next key can go through the door. */
    flush_keys();
    used_key = 0;
}

static void take_lantern(int cell)
{
    lantern = -1;
    cells[cell] = FLOOR;
    draw_cell(cell);
    move_light(cell, player);
    draw_bag(things);
    draw_message(dark_deck < 0 ? "You find a LANTERN. The lights are on, but it is cozy."
                               : "You find a LANTERN. It lights what is near you.");
}

static void install_parts(void)
{
    int before = installed;

    for (int part = FUEL_CELL; part < THINGS; part++) {
        if (things[part] == CARRIED) {
            things[part] = INSTALLED;
            installed++;
        }
    }
    if (installed == before) {
        draw_message("The pod needs a fuel cell, a nav chip and an oxygen tank.");
        return;
    }
    draw_bag(things);
    draw_message("Click. The part fits, and a light turns green.");
}

static void transport(void)
{
    int other = other_pad(position);

    if (rooms[other].state != KNOWN) {
        draw_message("NO CONNECTION. There must be a second platform.");
        return;
    }
    enter(other, PAD_CELL);
    draw_message("Your atoms arrive. Most of them in the correct order.");
}

/* Some rooms do something for the ship, one time. Returns 0 when the thing is not for that. */
static int use_station(int content)
{
    struct room_t *room = &rooms[position];

    if (room->looks & USED) {
        return 0;
    }
    if (room->layout == LAYOUT_SENSORS && content == 'a') {
        scan_ship();
        draw_message("The sensors scan the ship. All rooms are on your map now.");
        refresh_view();
    } else if (room->layout == LAYOUT_GARDEN && content == 'g') {
        draw_message("The flowers drip with nectar. You make a sugar cube of it.");
        add_sugar(1);
    } else if (room->layout == LAYOUT_GENERATORS && content == 'q' && dark_deck >= 0) {
        draw_message("The generator starts. The lights go on on deck ");
        putchar('A' + dark_deck);
        putchar('.');
        dark_deck = -1;
    } else {
        return 0;
    }
    room->looks |= USED;
    return 1;
}

/* Walks one cell, or uses what is in that cell. */
static void walk(int direction)
{
    int cell = player + cell_steps[direction];
    int content = cells[cell];

    used_key = walk_keys[direction];
    switch (content) {
        case '1':
        case '2':
        case '3':
        case '4':
            search(cell);
            return;
        case EMPTY:
            draw_message("You already searched this.");
            return;
        case BLOCKED + KEYCARD:
        case BLOCKED + FUSE:
        case BLOCKED + CUTTER:
            open_door(cell);
            return;
        case LANTERN:
            take_lantern(cell);
            return;
        case 'z':
            install_parts();
            return;
        case ANTS:
            draw_message("The ants want sugar. {1} scout a room  {2} open a blocked door  {3} find "
                         "the secret room");
            is_trading = 1;
            return;
        case 'i':
            draw_message(crate_text(position, cell));
            return;
        case 'b':
            use_terminal(position, cell, things);
            refresh_view();
            return;
        case FLOOR:
        case PAD:
            used_key = 0;
            steps++;
            move_player(player, cell);
            player = cell;
            if (content == PAD) {
                transport();
            }
            return;
        case DOOR:
            break;
        case LADDER:
            direction = UP;
            break;
        case HATCH:
            direction = DOWN;
            break;
        default:
            if (!use_station(content) && describe(content)) {
                draw_message(describe(content));
            }
            return;
    }
    used_key = 0;
    steps++;
    enter(neighbour(position, direction), arrival_cell(direction));
}

static void intro(void)
{
    clear_screen();
    text_at(3, 5, BOLD + CYAN, "D E R E L I C T");
    text_at(5, 5, WHITE, "You wake up in a cryo tube. The ship is silent.");
    text_at(6, 5, WHITE, "The escape pod is next door, but three parts are missing:");
    text_at(7, 5, BOLD + YELLOW, "a fuel cell, a nav chip and an oxygen tank.");
    text_at(9, 5, WHITE, "Walk into things to use them. The handbook is below the room.");
    text_at(10, 5, WHITE, "");
    put_keys("Each room has a sign with its position. {m} shows the map, {l} the logbook.");
    text_at(11, 5, WHITE, "Ants like sugar. They may do something for it.");
    text_at(13, 5, WHITE, "The game needs a terminal of 100 x 40 characters.");
    text_at(15, 5, ON_COLOR + WHITE, " Press a key ");
}

/* Returns the value of a hexadecimal digit, or -1. */
static int hex_value(int k)
{
    if (k >= '0' && k <= '9') {
        return k - '0';
    }
    k |= ' ';
    return k >= 'a' && k <= 'f' ? k - 'a' + 10 : -1;
}

/* The player accepts the number or types another one. */
static int ask_ship_number(int number)
{
    int digits = 4;

    clear_screen();
    text_at(3, 5, BOLD + CYAN, "S H I P   N U M B E R");
    text_at(5, 5, WHITE, "Each number is another ship. The same number is always the same ship.");
    text_at(6, 5, WHITE, "");
    put_keys("Press {Enter}, or use {Backspace} and type {0} - {9} and {A} - {F}.");
    text_at(8, 5, BOLD + YELLOW, "\033[?25h");
    put_hex(number);
    while (1) {
        int k = getchar();
        int value = hex_value(k);

        if ((k == '\r' || k == '\n') && digits) {
            return number;
        }
        if ((k == '\b' || k == 127) && digits) {
            number >>= 4;
            digits--;
            put_str("\b \b");
        } else if (value >= 0 && digits < 4) {
            number = (number << 4) | value;
            digits++;
            putchar("0123456789ABCDEF"[value]);
        }
    }
}

static void outro(void)
{
    int read = count_things(FIRST_ITEM, ALL_THINGS, READ);

    clear_screen();
    text_at(3, 5, BOLD + GREEN, "THE ESCAPE POD LEAVES THE SHIP");
    text_at(5, 5, WHITE, "Behind you, the lights go out, deck by deck.");
    text_at(7, 5, WHITE, "Rooms discovered: ");
    put_int(discovered);
    text_at(8, 5, WHITE, "Steps: ");
    put_int(steps);
    text_at(9, 5, WHITE, "Secret logs: ");
    put_int(read);
    put_str("/8");
    text_at(10, 5, WHITE, "Ship: ");
    put_hex(ship_number);
    if (sugar) {
        text_at(12, 5, WHITE,
                "The ants in the nav chip find your sugar cubes. They sing all the way.");
    }
    if (read < ITEMS) {
        text_at(14, 5, WHITE, "Something small waves from a window. What did you miss?");
        return;
    }
    text_at(14, 5, BOLD + YELLOW, "THE QUEEN IS AWAKE");
    text_at(16, 5, WHITE,
            "Now you remember. The ant farm was yours. You fed them, and they kept you safe.");
    text_at(17, 5, WHITE, "The nav chip hums. It is full of ants. They know the way home.");
    text_at(18, 5, WHITE,
            "On the chair next to you lies one sugar cube. They saved it for 80 years.");
}

int main(void)
{
    intro();
    /* The time until the key gives the number. */
    while (!key_waiting()) {
        random_byte();
    }
    read_key();
    ship_number = ask_ship_number((random_byte() << 8) | random_byte());
    elite = ship_number == 0x1337;
    text_at(10, 5, WHITE, "The ship wakes up");
    make_ship(ship_number);
    clear_screen();
    text_at(1, 3, BOLD + CYAN, elite ? "D3R3L1C7" : "DERELICT");
    text_at(1, 14, WHITE, "");
    put_keys("{w} {a} {s} {d} walk and use   {m} map   {l} logbook   {q} quit");
    draw_bag(things);
    draw_ship_number(ship_number);
    add_sugar(elite ? 13 : 0);
    enter(START, CENTER_CELL);
    draw_view();
    draw_message(elite ? "You climb out of the cryo tube. You have six legs. You are one of us."
                       : "You climb out of the cryo tube. The pod is in the west.");
    while (installed < PARTS) {
        int k = read_key();

        if (k == used_key) {
            continue;
        }
        used_key = 0;
        if (is_trading) {
            is_trading = 0;
            if (k >= '1' && k <= '3') {
                trade(position, k - '0');
                refresh_view();
                continue;
            }
        }
        switch (k) {
            case 'w':
                walk(NORTH);
                break;
            case 'd':
                walk(EAST);
                break;
            case 's':
                walk(SOUTH);
                break;
            case 'a':
                walk(WEST);
                break;
            case 'm':
                toggle_view(MAP);
                break;
            case 'l':
                toggle_view(LOGBOOK);
                break;
            case 'q':
                draw_message("Do you want to quit? {y} yes  {n} no");
                if (read_key() == 'y') {
                    close_screen();
                    return 0;
                }
                draw_message("");
                break;
            default:
                break;
        }
    }
    outro();
    close_screen();
    return 0;
}
