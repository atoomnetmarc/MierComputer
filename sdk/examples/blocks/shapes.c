/**
 * @file shapes.c
 * @brief The kinds of blocks: their names, colors and cells.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#include "shapes.h"

/* The colors are from the palette of 256 colors, because the 8 basic colors have no orange. */
const struct shape_t shapes[KINDS] = {
    {"Lanky Larry", "0;48;5;51", 4, 2, {{0, 1}, {1, 1}, {2, 1}, {3, 1}}},   /* I, cyan */
    {"Backward Boot", "0;48;5;21", 3, 4, {{0, 1}, {1, 1}, {2, 0}, {2, 1}}}, /* J, blue */
    {"Lazy Elbow", "0;48;5;214", 3, 4, {{0, 1}, {1, 1}, {2, 1}, {2, 2}}},   /* L, orange */
    {"Boxy Bob", "0;48;5;226", 2, 1, {{0, 0}, {0, 1}, {1, 0}, {1, 1}}},     /* O, yellow */
    {"Sleepy Snake", "0;48;5;46", 3, 2, {{0, 1}, {0, 2}, {1, 0}, {1, 1}}},  /* S, green */
    {"Tipsy Table", "0;48;5;129", 3, 4, {{1, 0}, {1, 1}, {1, 2}, {2, 1}}},  /* T, purple */
    {"Dizzy Lizzy", "0;48;5;196", 3, 2, {{0, 0}, {0, 1}, {1, 1}, {1, 2}}},  /* Z, red */
};
