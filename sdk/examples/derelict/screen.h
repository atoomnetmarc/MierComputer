/**
 * @file screen.h
 * @brief Draws the game with terminal escape sequences.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef SCREEN_H
#define SCREEN_H

/* A style is a color of the terminal, 0 - 7, plus one of these. */
#define BOLD     8  /* A bright color. */
#define ON_COLOR 16 /* Black on the color. */
#define BOLD_ON  24 /* Bright white on the color. */
#define WHITE    7
#define BLACK    0
#define YELLOW   3
#define GREEN    2
#define CYAN     6

void clear_screen(void);
/* Restores the terminal at the end of the game. */
void close_screen(void);
void set_style(int new_style);
void text_at(int row, int col, int style, const char *text);
/* 1: the messages are in the language of ship 0x1337, and the player looks different. */
extern int elite;
/* Writes white text at the cursor. "{w}" looks like the key w of a keyboard. */
void put_keys(const char *text);
/* Replaces the message below the room. The text can have keys. */
void draw_message(const char *text);
/* Writes x, y and deck at the cursor. x decreases to the west and y decreases to the south. */
void put_position(int pos);
/* Clears the part below the message, and writes its title. */
void draw_title(const char *title, const char *text);
/* Draws the room of cells[], its sign and the panel. */
void draw_room(int pos);
/* Draws the 2 characters of a cell content at a place on the screen. */
void draw_glyph(int row, int col, int content);
void draw_cell(int cell);
/* In the dark, moves the light of the lantern from around one cell to around another. */
void move_light(int from, int to);
/* Draws the player in a new room, with the light of the lantern. */
void draw_player(int cell);
/* Moves the player to a cell next to it. */
void move_player(int from, int to);
void draw_sugar(int sugar);
/* Writes 0x and 4 hexadecimal digits at the cursor. */
void put_hex(int number);
void draw_ship_number(int number);
/* Draws the things in the bag, the lantern and the number of items of the crew. */
void draw_bag(const unsigned char *things);

#endif /* SCREEN_H */
