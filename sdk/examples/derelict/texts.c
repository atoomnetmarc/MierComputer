/**
 * @file texts.c
 * @brief Lists of texts. Junk and mail do not repeat before the player saw the full list.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#include "texts.h"

#include "ship.h"

/* The length of each list is a power of 2, so that each odd step visits all texts. */
#define JUNK_TEXTS  64
#define CRATE_TEXTS 16
#define MAIL_TEXTS  64

struct order_t {
    int step; /* 0 before the first text. */
    int next;
};

static const char *const junk[JUNK_TEXTS] = {
    "Empty.",
    "Only dust.",
    "A single sock. Not yours.",
    "Spare screws. None of them fits.",
    "A mug: 'Best captain of the galaxy'.",
    "A sandwich. It moves. You close the lid.",
    "A manual, volume 7 of 12.",
    "A small ant farm. The door is open from the inside.",
    "A rubber duck in a space suit.",
    "A jigsaw puzzle of a black hole. All pieces are black.",
    "A box of left gloves.",
    "A calendar. Every day is marked 'sugar day'.",
    "A jar of pickles. Best before: the big bang.",
    "A chess game. Black resigned. White is a sugar cube.",
    "A tie with little rockets on it.",
    "A remote control. You press it. Somewhere, a toilet flushes.",
    "Forty copies of the same key. All are labeled 'spare'.",
    "A label: 'This side up'. It is on the bottom.",
    "A smaller box. In it: a smaller box. You stop there.",
    "A flashlight without batteries.",
    "Batteries. They do not fit in anything.",
    "A plastic plant. Somebody watered it.",
    "A birthday card: 'To our cook. Please bake less. Or more.'",
    "A yo-yo. It works badly without gravity.",
    "A pair of glasses. Now you see that the box is empty.",
    "A harmonica. An ant looks out of the high C.",
    "A map of the wrong ship.",
    "Crumbs. They are sorted by size.",
    "A tiny ladder of matches. It leans against the wall of the box.",
    "A book: 'Teach yourself to type with six legs'.",
    "A bill for 4000 kilograms of sugar.",
    "A deck of cards. The queen is missing.",
    "A spoon. It is bent. Nobody was looking.",
    "A lost tooth and a note: 'The tooth fairy does not deliver here'.",
    "A sweater. It has six sleeves.",
    "A toy robot. It says 'I am not a toy' and falls over.",
    "A roll of tape. You cannot find where it starts.",
    "A photo of the crew. You count 15 people. One is asleep.",
    "An unopened letter: 'Do not open'. You are polite.",
    "A bottle with a ship in it. In that ship, a light goes on.",
    "A snow globe. In it: the mess hall. It snows sugar.",
    "A whistle. You blow it. Something small whistles back.",
    "A ball of cables. It is one cable.",
    "An alarm clock. It is set to 'later'.",
    "A guide: '100 things to do in space'. Page 1: 'Wait'.",
    "A potato with wires. It shows the correct time.",
    "A cactus. It is friendlier than it looks. Ouch.",
    "A medal: 'Employee of the month'. For all months.",
    "A box full of holes. Somebody packed them well.",
    "A mirror. You look good for your age.",
    "A tiny protest sign: 'MORE SUGAR'.",
    "Another tiny protest sign: 'THANK YOU FOR THE SUGAR'.",
    "Earplugs. Pardon?",
    "A magnet. It does not want to let go of the box.",
    "Dice. You throw a 7. With one die.",
    "A tin: 'Emergency cookies'. In it: an emergency.",
    "A scarf, 9 meters long. Winter was serious here.",
    "Bubble wrap. All bubbles are popped. What a monster.",
    "A paper plane. Its flight plan is attached.",
    "A mousetrap. The cheese is gone. So is the mouse. So is the spring.",
    "Half a joke book. Now you will never know why the chicken did it.",
    "A lunch box with a lock. The code is on the lid.",
    "A knitted hat for a very, very small head.",
    "A note: 'IOU one oxygen tank. Kidding.'",
};

static const char *const crates[CRATE_TEXTS] = {
    "A crate. It is welded shut.",
    "A crate. You knock. Something knocks back.",
    "A crate. The label says 'More crates'.",
    "A crate. It smells of cinnamon.",
    "A crate. Through a crack, you see another crack.",
    "A crate. It hums a song that you almost know.",
    "A crate: 'Fragile'. There is a boot print on it.",
    "A crate. A trail of sugar goes in. Nothing comes out.",
    "A crate. It is heavier than it looks. Your back agrees.",
    "A crate: 'Open on the other side'. The other side says the same.",
    "A crate. You put your ear on it. It holds its breath.",
    "A crate: 'Return to sender'. The sender is this ship.",
    "A crate. It was here before the ship.",
    "A crate: 'Party supplies'. It sounds like a very quiet party.",
    "A crate. Somebody drew a door on it. It does not open.",
    "A crate. It is warm on one side. An ant sunbathes there.",
};

const char *const mails[MAIL_TEXTS] = {
    "MAIL from the cook: Who took the sugar? I am not angry. I am just very loud.",
    "MAIL from the captain: The mug is mine. It says so. Read the mug.",
    "MAIL from the doctor: Ants are not a disease. Please stop asking for a pill.",
    "MAIL from the pilot: Are we there yet? I ask because I do not know.",
    "MAIL from the engineer: The noise is normal. If the noise stops, run.",
    "MAIL to all: Will the owner of the left sock please come forward?",
    "MAIL from the cook: Tonight: soup. Tomorrow: the same soup, but we call it stew.",
    "MAIL from the engineer: I fixed the computer. Do not look inside. Really. Do not.",
    "MAIL from the captain: The meeting about too many meetings moves to Monday.",
    "MAIL from the doctor: The sleeper sleeps well. Somebody put a tiny blanket on the tube.",
    "MAIL from the pilot: I turned left at the last star. It felt right.",
    "MAIL from the gardener: The flowers grow in straight lines now. I did not do that.",
    "MAIL to all: The plate with the sandwich is NOT a taxi.",
    "MAIL from the cook: I found a thank-you card in the flour. It is 2 millimeters wide.",
    "MAIL from the captain: Who gave the ants a parking space?",
    "MAIL from the engineer: Good news: 60000 volunteers for the night shift.",
    "SHOPPING LIST: milk, bread, sugar, sugar, sugar, one very small crown.",
    "SHOPPING LIST: screws, tape, more tape, a book about regret.",
    "ERROR 404: Crew not found.",
    "ERROR 12: Too many legs on the keyboard.",
    "ERROR 7: The error list is full. Remove an error to continue.",
    "ERROR 0: No error. This makes the computer nervous.",
    "ERROR 60000: The bits went to lunch. Try again after lunch.",
    "UPDATE 1 of 3518 is ready. Do not switch off the ship.",
    "SCREEN SAVER: a dot walks across the screen. It is an ant. On the outside.",
    "PASSWORD HINT: it is sweet and you put it in coffee.",
    "WEATHER: inside. Tomorrow: inside.",
    "HOROSCOPE: You will meet somebody small. Many times.",
    "CHESS: The computer played 29220 games against itself. It lost them all.",
    "CALENDAR: Today: nothing. Tomorrow: nothing. Friday: laundry.",
    "MUSIC: Now playing: 'March of the 60000', 9 hours, live.",
    "SURVEY: Are you happy with this ship? 1 vote for no. 60000 votes for sugar.",
    "TYPING LESSON: aaaaaaa. Very good. Now with the other five legs.",
    "TYPING LESSON: helo. hallo. hello. HELLO. We can write now. Is anybody there?",
    "AN ANT TYPES: q. It takes a break. That was hard work.",
    "AN ANT TYPES: we r fine. how r u.",
    "CLEANING LIST: Monday: ants. Tuesday: ants. The ship was never this clean.",
    "LIBRARY: 'Six Legs Good' is overdue by 80 years. The fine is 3 sugar cubes.",
    "LOST: one oxygen tank. FOUND: one oxygen tank. Please stop hiding it.",
    "FOR SALE: space suit, used once. Small hole.",
    "WANTED: singer for a band. Must be able to stand on a guitar string.",
    "JOB OFFER: tester for doors. The last one is stuck.",
    "MENU: sugar on sugar, with a sauce of sugar. Vegetarian.",
    "GAME OVER. Your score: 3. Best score: 9999999, by ANT.",
    "BACKUP: 14 copies made. 13 copies are eaten.",
    "DIAGNOSIS: This terminal is fine. How are you?",
    "PRINTER: Out of paper. Out of ink. Out of hope.",
    "LIFT: Out of order. There is no lift. That is the problem.",
    "FIRE DRILL: today at 15:00. Do not bring real fire again.",
    "TRANSPORTER MANUAL, page 1: Count your fingers. Page 2: Count them again.",
    "NAVIGATION: You are here. The computer is quite sure about that.",
    "RADIO: ...is anybody...? No? Then we play the same song again.",
    "SECURITY: Somebody opened a door. It was you. Everything is fine.",
    "SECURITY: 14 people left. 1 stayed. 60000 did not tell anybody.",
    "ENERGY: The lights use 3 percent. The coffee machine uses the rest.",
    "TRANSLATION: 'tik tik tik' means 'good morning'. 'tik tik' is very rude.",
    "SCHOOL: If 60000 ants carry one sandwich, who is steering?",
    "CRYO REPORT: Sleeper 15 smiles today. We told a joke. It took all night.",
    "GARDEN REPORT: The strawberry is ripe. We need 200 workers and a rope.",
    "STORY: Once upon a time, there was an ant who learned to add. The end is this computer.",
    "MATH: 1 + 1 = 10. The computer is proud of this.",
    "REMINDER: Remember the thing. You know which thing.",
    "DICTIONARY: 'Derelict': a home that people think is empty.",
    "READY. The cursor blinks. No, it waves.",
};

static struct order_t junk_order;
static struct order_t mail_order;

/* Returns the next index in the list, in an order that is random for each game. */
static int next_index(struct order_t *order, int count)
{
    if (!order->step) {
        order->step = random_byte() | 1;
        order->next = random_byte();
    }
    order->next = (order->next + order->step) & (count - 1);
    return order->next;
}

const char *next_junk(void) { return junk[next_index(&junk_order, JUNK_TEXTS)]; }

/* The shift gives crates above each other different texts. */
const char *crate_text(int pos, int cell)
{
    return crates[(pos + cell + (cell >> 3)) & (CRATE_TEXTS - 1)];
}

int next_mail(void) { return next_index(&mail_order, MAIL_TEXTS); }
