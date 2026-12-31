/**
 * @file logbook.c
 * @brief The items of the crew and their secret logs.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#include "logbook.h"

#include "screen.h"
#include "ship.h"

#define FIRST_ROW 23
#define FIRST_COL 3
#define LOG_COL   22

/* The state of each item on the screen. */
static unsigned char shown[ITEMS];

/* The first 4 items are in the unique rooms of deck A to D. */
const char *const item_names[] = {
    "Captain's diary", "Recipe book", "Sugar crown",      "Punch card",
    "Ballot paper",    "Boat list",   "Feeding schedule", "Cryo label",
};

/* At most 78 characters each. */
const char *const secret_logs[] = {
    "The ants asked me to hide the pod parts. They fear that the sleeper leaves.",
    "The sandwich walks because ants carry it. I bake for them every night.",
    "We voted for a queen. We chose the one who sleeps. - The ants",
    "The main computer died on day 2. I put the ant farm in it. Nobody noticed.",
    "The vote was not 14 to 60000. Two of us voted with the ants.",
    "The ants say that the sleeper left on the first boat. We believed them.",
    "Monday: sugar. Tuesday: sugar. Signed by the sleeper, before the long sleep.",
    "Wake up on: never. Below it, in very small letters: when the sugar is gone.",
};

static void draw_line(int item, int state)
{
    int row = FIRST_ROW + item;

    shown[item] = state;
    if (!state) {
        text_at(row, FIRST_COL, BOLD + BLACK, "?");
        return;
    }
    text_at(row, FIRST_COL, BOLD + YELLOW, item_names[item]);
    if (state == READ) {
        text_at(row, LOG_COL, WHITE, secret_logs[item]);
    } else {
        text_at(row, LOG_COL, BOLD + BLACK, "Take it to a terminal.");
    }
}

void draw_logbook(const unsigned char *things)
{
    draw_title(" LOGBOOK ",
               "The items of the crew. Each deck hides one room that is not on any plan.");
    for (int item = 0; item < ITEMS; item++) {
        draw_line(item, things[FIRST_ITEM + item]);
    }
}

void update_logbook(const unsigned char *things)
{
    for (int item = 0; item < ITEMS; item++) {
        int state = things[FIRST_ITEM + item];

        if (state != shown[item]) {
            draw_line(item, state);
        }
    }
}
