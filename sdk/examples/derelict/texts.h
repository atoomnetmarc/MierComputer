/**
 * @file texts.h
 * @brief Lists of texts that do not repeat before the player saw the full list.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef TEXTS_H
#define TEXTS_H

/* What the player finds in a container without a thing. */
const char *next_junk(void);
/* What the player notices at the crate in the cell. Each crate keeps its text. */
const char *crate_text(int pos, int cell);
/* What a terminal shows when there is no tip to give. next_mail returns an index. */
extern const char *const mails[];
int next_mail(void);

#endif /* TEXTS_H */
