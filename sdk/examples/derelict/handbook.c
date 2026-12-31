/**
 * @file handbook.c
 * @brief The names and descriptions of the symbols.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#include "handbook.h"

#include "room.h"
#include "screen.h"
#include "ship.h"

#define FIRST_ROW 23
#define ROWS      12
#define FIRST_COL 3
#define COL_WIDTH 32

struct entry_t {
    int content;
    const char *name;
};

/* ROWS entries in each column of the list. */
static const struct entry_t entries[] = {
    {PLAYER, "You"},
    {'1', "Container: search it"},
    {EMPTY, "Container: searched"},
    {LADDER, "Ladder to the deck above"},
    {HATCH, "Ladder to the deck below"},
    {PAD, "Transporter platform"},
    {'z', "Dock for the pod parts"},
    {ANTS, "Ants: they trade for sugar"},
    {BLOCKED + KEYCARD, "Locked door: keycard"},
    {BLOCKED + FUSE, "Door without power: fuse"},
    {BLOCKED + CUTTER, "Jammed door: cutter"},
    {'x', "Your cryo tube"},

    {LANTERN, "Lantern: light in the dark"},
    {IN_DARK, "Something in the dark"},
    {'a', "Console"},
    {'b', "Terminal: tips, crew logs"},
    {'c', "Chair"},
    {'d', "Table"},
    {'e', "Pillow"},
    {'f', "Blanket"},
    {'g', "Flowers"},
    {'h', "Bushes"},
    {'i', "Crate"},
    {'u', "Medicine"},

    {'w', "Cryo tube"},
    {'s', "Window with stars"},
    {'v', "Hull of a pod or shuttle"},
    {'j', "Pipe"},
    {'l', "Pipe joint"},
    {'y', "Valve"},
    {'o', "Tank"},
    {'p', "Ice"},
    {'q', "Generator coil"},
    {'r', "Warning light"},
    {'m', "Reactor core"},
    {'n', "Reactor shield"},
};

static const char *const descriptions[] = {
    "A console. All its screens show the same error.",
    0, /* A terminal has its own texts. */
    "A chair. It is still warm. No, that is you.",
    "A table. Somebody carved 'MC was here' into it.",
    "A pillow. You slept enough.",
    "A bed with a blanket. You slept enough.",
    "Flowers. They grow well without a crew.",
    "Bushes. Something rustles. It is the air vent.",
    0, /* A crate has its own texts. */
    "A pipe. It gurgles.",
    "A pipe. It is cold.",
    "A pipe joint. It drips.",
    "The reactor core. Do not touch it. You touched it.",
    "The reactor shield. It hums.",
    "A tank. It sounds hollow.",
    "Ice. The cooling still works here.",
    "A generator coil. Your hair stands up.",
    "A warning light. It warns of everything.",
    "A window. Stars, and nothing else.",
    "A window. Stars, and nothing else.",
    "Medicine. The date on it is 80 years ago.",
    "Hull plates. They look strong.",
    "A cryo tube. It is empty. Where is everybody?",
    "Your cryo tube. You slept enough.",
    "A valve. It does not move.",
};

/* From 'W'. These are not in the list. */
static const char *const unique_descriptions[] = {
    "The sugar jar of the captain. It is empty. There is a thank-you note in it.",
    "A plate with a sandwich. It turns its best side to you.",
    "A throne of sugar cubes. It has exactly your size.",
    "The main computer. Thousands of ants pass bits to each other. It says: HELLO.",
};

const char *describe(int content)
{
    if (content >= 'W' && content <= 'Z') {
        return unique_descriptions[content - 'W'];
    }
    return content >= 'a' && content <= 'y' ? descriptions[content - 'a'] : 0;
}

void draw_handbook(void)
{
    const struct entry_t *entry = entries;

    draw_title(" HANDBOOK ", "Walk into a thing to use it or to look at it.");
    for (int col = FIRST_COL; col < FIRST_COL + 3 * COL_WIDTH; col += COL_WIDTH) {
        for (int row = FIRST_ROW; row < FIRST_ROW + ROWS; row++) {
            draw_glyph(row, col, entry->content);
            text_at(row, col + 4, WHITE, entry->name);
            entry++;
        }
    }
}
