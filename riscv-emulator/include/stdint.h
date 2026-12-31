/**
 * @file stdint.h
 * @brief Freestanding stdint.h for miercomputer-tcc: the types and limits that
 * the emulator library uses. MierComputer has 32-bit int and pointers.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef STDINT_H_
#define STDINT_H_

typedef signed char int8_t;
typedef unsigned char uint8_t;
typedef short int16_t;
typedef unsigned short uint16_t;
typedef int int32_t;
typedef unsigned int uint32_t;
typedef long long int64_t;
typedef unsigned long long uint64_t;
typedef unsigned int uintptr_t;

#define UINT8_MAX  0xFF
#define INT32_MIN  (-0x7FFFFFFF - 1)
#define UINT32_MAX 0xFFFFFFFFU

#endif
