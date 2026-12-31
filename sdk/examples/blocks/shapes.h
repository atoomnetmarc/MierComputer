/**
 * @file shapes.h
 * @brief The kinds of blocks: their names, colors and cells.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef SHAPES_H
#define SHAPES_H

#define KINDS 7
#define CELLS 4 /* The cells of a block. */
#define BOX   4 /* The size of the largest box. */

/* 32 bytes, so that the index in shapes[] is a shift. */
struct shape_t {
    char name[16];
    const char *style;             /* The parameters of the escape sequence for the color. */
    unsigned char size;            /* The block turns in a size x size box. */
    unsigned char turns;           /* The number of turns with a different shape. */
    unsigned char cells[CELLS][2]; /* Row and column in the box. */
};

extern const struct shape_t shapes[KINDS];

#endif /* SHAPES_H */
