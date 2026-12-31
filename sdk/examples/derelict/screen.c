/**
 * @file screen.c
 * @brief Draws the game with terminal escape sequences.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#include "screen.h"

#include "layouts.h"
#include "miercomputer.h"
#include "room.h"
#include "ship.h"

#define ESC "\033"

/* SO and SI select the character set of the room and of text. In the room, the DEC line drawing
   characters replace ` to ~. */
#define DRAWING "\016"
#define TEXT    "\017"

#define ROOM_TOP    3
#define ROOM_LEFT   3
#define PANEL_COL   57
#define ITEMS_ROW   14
#define SUGAR_ROW   15
#define SHIP_ROW    16
#define LANTERN_ROW 17
#define MESSAGE_ROW 19
#define TITLE_ROW   21

#define NO_STYLE (-1)

#define ANT_PLAYER '&' /* The player in ship 0x1337. */

int elite;

static int style = NO_STYLE;
static int is_dark; /* The room on the screen has no light. */

/* The style plus '0', and the 2 characters of each cell. A wall has the color of the deck. */
static const char *const glyphs[128] = {
    [WALL] = "   ",
    [FLOOR] = "7  ",
    [DOOR] = "7  ",
    [LADDER] = "M/\\",
    [HATCH] = "M\\/",
    [PAD] = "=<>",
    [LANTERN] = "K**",
    [IN_DARK] = "8aa",
    [PLAYER] = "L()",
    [ANT_PLAYER] = "L%,",
    [BLOCKED + KEYCARD] = "I==",
    [BLOCKED + FUSE] = "H%%",
    [BLOCKED + CUTTER] = ";XX",
    ['1'] = ";[]",
    ['2'] = ";[]",
    ['3'] = ";[]",
    ['4'] = ";[]",
    [EMPTY] = "8[]",
    ['V'] = "3%,", /* Ants. */
    ['W'] = "O[]", /* The unique things of the unique rooms of deck A to D. */
    ['X'] = "K==",
    ['Y'] = "M/\\",
    ['Z'] = ":%%",
    ['a'] = "<==", /* Console. */
    ['b'] = ":>:", /* Terminal. */
    ['c'] = "7tu", /* Chair. */
    ['d'] = "C  ", /* Table. */
    ['e'] = "G  ", /* Pillow. */
    ['f'] = "D  ", /* Blanket. */
    ['g'] = ":``", /* Plants. */
    ['h'] = "2ff",
    ['i'] = "3aa", /* Crate. */
    ['j'] = "6qq", /* Pipes. */
    ['k'] = "6xx",
    ['l'] = "6nn",
    ['m'] = "I``", /* Reactor core. */
    ['n'] = "1aa", /* Reactor shield. */
    ['o'] = "F%%", /* Tank. */
    ['p'] = ">**", /* Ice. */
    ['q'] = "=##", /* Coil. */
    ['r'] = "9!!", /* Warning light. */
    ['s'] = "H .", /* Stars. */
    ['t'] = "H* ",
    ['u'] = "I++", /* Medicine. */
    ['v'] = "G  ", /* Hull. */
    ['w'] = "N::", /* Cryo tube. */
    ['x'] = ">::", /* The open cryo tube of the player. */
    ['y'] = "9%%", /* Valve. */
    ['z'] = "J<>", /* Dock for the parts. */
};

/* The escape sequence of each style as one string, because a room has many changes of style. */
static const char *const styles[] = {
    /* clang-format off */
    ESC "[0;30m", ESC "[0;31m", ESC "[0;32m", ESC "[0;33m",
    ESC "[0;34m", ESC "[0;35m", ESC "[0;36m", ESC "[0;37m",
    ESC "[0;1;30m", ESC "[0;1;31m", ESC "[0;1;32m", ESC "[0;1;33m",
    ESC "[0;1;34m", ESC "[0;1;35m", ESC "[0;1;36m", ESC "[0;1;37m",
    ESC "[0;30;40m", ESC "[0;30;41m", ESC "[0;30;42m", ESC "[0;30;43m",
    ESC "[0;30;44m", ESC "[0;30;45m", ESC "[0;30;46m", ESC "[0;30;47m",
    ESC "[0;1;37;40m", ESC "[0;1;37;41m", ESC "[0;1;37;42m", ESC "[0;1;37;43m",
    ESC "[0;1;37;44m", ESC "[0;1;37;45m", ESC "[0;1;37;46m", ESC "[0;1;37;47m",
    /* clang-format on */
};

static const unsigned char deck_colors[] = {6, 2, 3, 1};
static const char *const deck_names[] = {
    "DECK A - BRIDGE     ",
    "DECK B - CREW       ",
    "DECK C - CARGO      ",
    "DECK D - ENGINEERING",
};

static const char *const thing_names[] = {
    [KEYCARD] = "Keycard",     [FUSE] = "Fuse",         [CUTTER] = "Cutter",
    [FUEL_CELL] = "Fuel cell", [NAV_CHIP] = "Nav chip", [OXYGEN_TANK] = "Oxygen tank",
};

/* Writes n < 100 in decimal, faster than put_int. */
static void put_small(int n)
{
    int tens = '0';

    while (n >= 10) {
        n -= 10;
        tens++;
    }
    if (tens != '0') {
        putchar(tens);
    }
    putchar('0' + n);
}

static void move_to(int row, int col)
{
    put_str(ESC "[");
    put_small(row);
    putchar(';');
    put_small(col);
    putchar('H');
}

void set_style(int new_style)
{
    if (new_style != style) {
        style = new_style;
        put_str(styles[style]);
    }
}

void clear_screen(void)
{
    put_str(TEXT ESC ")0" ESC "[0m" ESC "[2J" ESC "[?25l");
    style = NO_STYLE;
}

void close_screen(void) { put_str(ESC "[0m" ESC "[?25h\n"); }

void text_at(int row, int col, int new_style, const char *text)
{
    move_to(row, col);
    set_style(new_style);
    put_str(text);
}

static int elite_char(int c)
{
    switch (c | ' ') {
        case 'a':
            return '4';
        case 'e':
            return '3';
        case 'i':
            return '1';
        case 'o':
            return '0';
        case 's':
            return '5';
        case 't':
            return '7';
        default:
            return c;
    }
}

void put_keys(const char *text)
{
    for (; *text; text++) {
        if (*text == '{') {
            set_style(ON_COLOR + WHITE);
            putchar(' ');
        } else if (*text == '}') {
            putchar(' ');
            set_style(WHITE);
        } else {
            putchar(elite && style == WHITE ? elite_char(*text) : *text);
        }
    }
}

void draw_message(const char *text)
{
    text_at(MESSAGE_ROW, ROOM_LEFT, WHITE, ESC "[K");
    put_keys(text);
}

void draw_title(const char *title, const char *text)
{
    text_at(TITLE_ROW, ROOM_LEFT, WHITE, ESC "[J");
    set_style(ON_COLOR + WHITE);
    put_str(title);
    set_style(WHITE);
    put_str("  ");
    put_str(text);
}

static void move_to_cell(int cell)
{
    move_to(ROOM_TOP + (cell >> ROW_SHIFT), ROOM_LEFT + ((cell & (CELL(1, 0) - 1)) << 1));
}

/* Writes the 2 characters of a cell at the cursor. */
static void put_glyph(int content)
{
    const char *glyph = glyphs[content];

    set_style(*glyph - '0');
    put_str(DRAWING);
    put_str(glyph + 1);
    put_str(TEXT);
}

void draw_glyph(int row, int col, int content)
{
    move_to(row, col);
    put_glyph(content);
}

/* In the dark, things and containers look the same. Ants stay visible. */
#define NEEDS_LIGHT(content) ((content) > ANTS || ((content) >= '1' && (content) <= EMPTY))

static void draw_lit_cell(int cell, int is_lit)
{
    move_to_cell(cell);
    put_glyph(!is_lit && NEEDS_LIGHT(cells[cell]) ? IN_DARK : cells[cell]);
}

void draw_cell(int cell) { draw_lit_cell(cell, !is_dark || lantern < 0); }

/* A center that is not near a thing in the room. */
#define NO_CENTER (-CELL(2, 0))

/* The light is a block of 5 x 5 cells. */
#define LIGHT_SIZE 5

/* Draws the things around the center, but not those that are also around the other center. */
static void draw_around(int center, int other, int is_lit)
{
    int first = center - CELL(2, 2);

    for (int row = first; row < first + CELL(LIGHT_SIZE, 0); row += CELL(1, 0)) {
        for (int cell = row; cell < row + LIGHT_SIZE; cell++) {
            int offset = cell - other + CELL(2, 2);

            if (cell >= 0 && cell < CELL(ROOM_ROWS, 0) && NEEDS_LIGHT(cells[cell]) &&
                (offset < 0 || offset >= CELL(LIGHT_SIZE, 0) ||
                 (offset & (CELL(1, 0) - 1)) >= LIGHT_SIZE)) {
                draw_lit_cell(cell, is_lit);
            }
        }
    }
}

void move_light(int from, int to)
{
    if (is_dark) {
        draw_around(from, to, 0);
        draw_around(to, from, 1);
    }
}

void draw_player(int cell)
{
    if (is_dark && lantern < 0) {
        draw_around(cell, NO_CENTER, 1);
    }
    move_to_cell(cell);
    put_glyph(elite ? ANT_PLAYER : PLAYER);
}

/* Moves from the first cell to the second with relative moves, because this takes less time than
   move_to. */
void move_player(int from, int to)
{
    draw_cell(from);
    if (to == from - 1) {
        put_str(ESC "[4D");
    } else if (to < from) {
        put_str(ESC "[A" ESC "[2D");
    } else if (to > from + 1) {
        put_str(ESC "[B" ESC "[2D");
    }
    put_glyph(elite ? ANT_PLAYER : PLAYER);
    if (lantern < 0) {
        move_light(from, to);
    }
}

void put_position(int pos)
{
    putchar('1' + SHIP_X(pos));
    putchar('-');
    putchar('8' - SHIP_Y(pos));
    putchar('-');
    putchar('A' + DECK(pos));
}

/* Writes a row of the room, up to the 0 after the last column. Writes a run of equal cells without
   put_str, because a room has 375 cells. */
static void put_cells(const unsigned char *cell, int wall_style)
{
    while (*cell) {
        int content = *cell;
        const char *glyph = glyphs[is_dark && NEEDS_LIGHT(content) ? IN_DARK : content];
        char left = glyph[1];
        /* In the dark, each second character of a wall is a checkerboard. */
        char right = is_dark && content == WALL ? 'a' : glyph[2];

        set_style(content == WALL ? wall_style : *glyph - '0');
        do {
            UART_TX = left;
            UART_TX = right;
        } while (*++cell == content);
    }
}

void draw_room(int pos)
{
    int deck = DECK(pos);
    int color = deck_colors[deck];

    is_dark = deck == dark_deck;
    put_str(DRAWING);
    for (int r = 0; r < ROOM_ROWS; r++) {
        const unsigned char *cell = &cells[CELL(r, 0)];

        move_to_cell(CELL(r, 0));
        put_cells(cell, ON_COLOR + color);
    }
    put_str(TEXT);
    if (is_dark && pos == lantern) {
        draw_around(LANTERN_CELL, NO_CENTER, 1);
    }
    text_at(ROOM_TOP, ROOM_LEFT + 4, ON_COLOR + WHITE, " ");
    put_position(pos);
    putchar(' ');
    text_at(ROOM_TOP, PANEL_COL, BOLD_ON + color, " ");
    put_str(layout_names[rooms[pos].layout]);
    putchar(' ');
    set_style(WHITE);
    put_str(ESC "[K");
    text_at(ROOM_TOP + 1, PANEL_COL, color, deck_names[deck]);
}

void draw_bag(const unsigned char *things)
{
    int items = 0;

    for (int thing = KEYCARD; thing < THINGS; thing++) {
        int state = things[thing];
        int part = thing >= FUEL_CELL;

        text_at(ROOM_TOP + 2 + thing + part, PANEL_COL, state ? BOLD + YELLOW : BOLD + BLACK,
                state ? "[*] " : "[ ] ");
        put_str(state || part ? thing_names[thing] : "?");
        if (state == INSTALLED) {
            set_style(BOLD + GREEN);
            put_str(" in the pod");
        }
    }
    for (int thing = FIRST_ITEM; thing < ALL_THINGS; thing++) {
        items += things[thing] != 0;
    }
    text_at(ITEMS_ROW, PANEL_COL, WHITE, "Crew items: ");
    put_small(items);
    put_str("/8");
    if (lantern < 0) {
        text_at(LANTERN_ROW, PANEL_COL, BOLD + YELLOW, "Lantern");
    }
}

void draw_sugar(int sugar)
{
    text_at(SUGAR_ROW, PANEL_COL, WHITE, "Sugar cubes: ");
    put_small(sugar);
    putchar(' ');
}

void put_hex(int number)
{
    put_str("0x");
    for (int shift = 12; shift >= 0; shift -= 4) {
        putchar("0123456789ABCDEF"[(number >> shift) & 15]);
    }
}

void draw_ship_number(int number)
{
    text_at(SHIP_ROW, PANEL_COL, WHITE, "Ship: ");
    put_hex(number);
}
