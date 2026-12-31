/**
 * @file string.h
 * @brief Freestanding string.h for miercomputer-tcc. memset is in
 * miercomputer-libtcc1.a.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef STRING_H_
#define STRING_H_

#include <stddef.h>

void *memset(void *s, int c, size_t n);

#endif
