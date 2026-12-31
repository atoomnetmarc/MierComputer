/**
 * @file tcc_lib.c
 * @brief Runtime library test of the miercomputer target of TinyCC.
 *
 * miercomputer-tcc compiles this program and links it with
 * miercomputer-libtcc1.a for the simavr test, and the host compiler
 * compiles it with -DHOST for the expected output. Each check folds the
 * results of one row of operands into a checksum and writes it to the
 * UART, because each UART byte costs about 12500 cycles. The checks cover
 * *, /, %, variable shifts, their 64-bit forms, struct assignment, local
 * initializers, memmove and memset.
 *
 * INT_MIN / -1 and LLONG_MIN / -1 overflow, and the x86 host traps on
 * them, so the program does not divide these.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#ifdef HOST
#include <stdio.h>
#include <string.h>
#define PUT(c) putchar(c)
#else
#define PUT(c) (*(volatile char *)0xFF000000 = (char)(c))
void *memmove(void *dest, const void *src, __SIZE_TYPE__ n);
void *memset(void *s, int c, __SIZE_TYPE__ n);
#endif

#define COUNT(a) ((int)(sizeof(a) / sizeof((a)[0])))

const int v32[] = {0, 1, -1, 7, -10, 0x7FFFFFFF, (int)0x80000000, 0x12345678};
const long long v64[] = {0,
                         1,
                         -1,
                         10,
                         -7,
                         0xFFFFFFFFLL,
                         0x100000000LL,
                         0x7FFFFFFFFFFFFFFFLL,
                         (long long)0x8000000000000000ULL,
                         0x123456789ABCDEF0LL};
const int counts32[] = {0, 1, 7, 8, 31};
const int counts64[] = {0, 1, 31, 32, 33, 63};

static void put32(unsigned x);
static unsigned mix(unsigned h, unsigned x);
static unsigned mix64(unsigned h, unsigned long long x);
static void ops32(void);
static void shifts32(void);
static void ops64(void);
static void shifts64(void);
static void memory(void);

int main(void)
{
    ops32();
    shifts32();
    ops64();
    shifts64();
    memory();
}

static void put32(unsigned x)
{
    PUT(x);
    PUT(x >> 8);
    PUT(x >> 16);
    PUT(x >> 24);
}

static unsigned mix(unsigned h, unsigned x) { return (h << 1 | h >> 31) ^ x; }

static unsigned mix64(unsigned h, unsigned long long x) { return mix(mix(h, x), x >> 32); }

static void ops32(void)
{
    int i, j;

    for (i = 0; i < COUNT(v32); i++) {
        int a = v32[i];
        unsigned div = 0, mod = 0, udiv = 0, umod = 0, mul = 0;

        for (j = 0; j < COUNT(v32); j++) {
            int b = v32[j];

            mul = mix(mul, a * b);
            if (b == 0) {
                continue;
            }
            udiv = mix(udiv, (unsigned)a / (unsigned)b);
            umod = mix(umod, (unsigned)a % (unsigned)b);
            if (a == (int)0x80000000 && b == -1) {
                continue;
            }
            div = mix(div, a / b);
            mod = mix(mod, a % b);
        }
        put32(div);
        put32(mod);
        put32(udiv);
        put32(umod);
        put32(mul);
    }
}

static void shifts32(void)
{
    int i, j;

    for (i = 0; i < COUNT(v32); i++) {
        unsigned shl = 0, shr = 0, sar = 0;

        for (j = 0; j < COUNT(counts32); j++) {
            int n = counts32[j];

            shl = mix(shl, (unsigned)v32[i] << n);
            shr = mix(shr, (unsigned)v32[i] >> n);
            sar = mix(sar, v32[i] >> n);
        }
        put32(shl);
        put32(shr);
        put32(sar);
    }
}

static void ops64(void)
{
    int i, j;

    for (i = 0; i < COUNT(v64); i++) {
        long long a = v64[i];
        unsigned div = 0, mod = 0, udiv = 0, umod = 0, mul = 0;

        for (j = 0; j < COUNT(v64); j++) {
            long long b = v64[j];

            mul = mix64(mul, a * b);
            if (b == 0) {
                continue;
            }
            udiv = mix64(udiv, (unsigned long long)a / (unsigned long long)b);
            umod = mix64(umod, (unsigned long long)a % (unsigned long long)b);
            if (a == (long long)0x8000000000000000ULL && b == -1) {
                continue;
            }
            div = mix64(div, a / b);
            mod = mix64(mod, a % b);
        }
        put32(div);
        put32(mod);
        put32(udiv);
        put32(umod);
        put32(mul);
    }
}

static void shifts64(void)
{
    int i, j;

    for (i = 0; i < COUNT(v64); i++) {
        unsigned shl = 0, shr = 0, sar = 0;

        for (j = 0; j < COUNT(counts64); j++) {
            int n = counts64[j];

            shl = mix64(shl, (unsigned long long)v64[i] << n);
            shr = mix64(shr, (unsigned long long)v64[i] >> n);
            sar = mix64(sar, v64[i] >> n);
        }
        put32(shl);
        put32(shr);
        put32(sar);
    }
}

struct pair_t {
    int a;
    char b[7];
};

static void put_bytes(const char *p, int n)
{
    int i;

    for (i = 0; i < n; i++) {
        PUT(p[i]);
    }
}

static void memory(void)
{
    struct pair_t s = {0x11223344, "abcdef"};
    struct pair_t t = {0};
    int z[5] = {9};
    char str[10] = "xy";
    char buf[12] = "0123456789A";

    t = s;
    put32(t.a);
    put_bytes(t.b, sizeof(t.b));
    put_bytes((const char *)z, sizeof(z));
    put_bytes(str, sizeof(str));
    memmove(buf + 2, buf, 6);
    put_bytes(buf, sizeof(buf));
    memmove(buf, buf + 3, 6);
    put_bytes(buf, sizeof(buf));
    memset(buf + 1, 'z', 4);
    put_bytes(buf, sizeof(buf));
}
