/**
 * @file tcc_test.c
 * @brief Code generator test of the miercomputer target of TinyCC.
 *
 * miercomputer-tcc compiles this program for the simavr test, and the host
 * compiler compiles it with -DHOST for the expected output. Each check
 * writes its result to the UART with PUT(). The checks cover loads and
 * stores of locals, globals and pointers, a pointer initializer, 32-bit
 * and 64-bit arithmetic, compares, branches, calls with arguments and
 * return values, calls just before a return, the frame around calls, nested
 * loops, loops without a pass, switch and goto, and jumps and frames at the
 * limits of br and lea.
 *
 * The start of the image copies the initial values of the globals to RAM.
 * _start of miercomputer-libtcc1.a writes the zero-initialized globals before main. The
 * test fills the RAM with 0xA5 first, so that the zeros are visible. The
 * program uses no operation that calls the runtime library (multiply,
 * divide, modulo, variable shift).
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#ifdef HOST
#include <stdio.h>
#define PUT(c) putchar(c)
#else
#define PUT(c) (*(volatile char *)0xFF000000 = (char)(c))
#endif

int g_int = 0x12345678;
signed char g_char = -5;
unsigned short g_short = 0xBEEF;
long long g_ll = 0x123456789ABCDEF0LL;
const char g_str[] = "tcc";
/* R_MIERCOMPUTER_32 with an addend */
const char *const g_ptr = g_str + 2;
const int vals[] = {0, 1, -1, 5, 0x7FFFFFFF, (int)0x80000000};
int g_zero[3];

static void put32(unsigned x);
static void put64(unsigned long long x);
static void locals(void);
static void pointers(void);
static void arith(unsigned a, unsigned b, int s);
static void compares(void);
static void compare_values(int f, int a, int b, signed char c);
static void narrow_stores(long long x);
static void walk(const char *s, int n);
static void ops64(unsigned long long a, unsigned long long b);
static void calls(void);
static void first_argument(int i, int n);
static void long_loop(int n);
static void globals(void);
static void jump_range(int n);
static void frame_range(void);
static void local_addresses(void);
static void nested_loops(int n);
static void switches(void);
static void gotos(int n);
static void last_calls(int n);
static void no_pass(int n, signed char c);
static int count_to(const char *s, char end);

int main(void)
{
    locals();
    put32(g_int);
    put32(g_char);
    put32(g_short);
    put64(g_ll);
    PUT(g_str[1]);
    PUT(*g_ptr);
    pointers();
    arith(0x89ABCDEF, 0x76543211, -0x12345678);
    arith(0xFFFFFFFF, 1, 0x7FFFFFF0);
    compares();
    compare_values(0, 7, 0, -3);
    compare_values(1, 7, 0, -3);
    compare_values(1, -7, 0, 3);
    narrow_stores(0x1122334455667788LL);
    walk(g_str, 13);
    ops64(0x00000001FFFFFFFFULL, 1);
    ops64(0x0000000100000000ULL, 0x8000000000000001ULL);
    calls();
    first_argument(1, 3);
    long_loop(3);
    globals();
    jump_range(0);
    jump_range(1);
    jump_range(3);
    frame_range();
    local_addresses();
    nested_loops(5);
    switches();
    gotos(4);
    last_calls(5);
    no_pass(0, -1);
    put32(count_to(g_str, 'o'));
}

static void put32(unsigned x)
{
    PUT(x);
    PUT(x >> 8);
    PUT(x >> 16);
    PUT(x >> 24);
}

static void put64(unsigned long long x)
{
    put32(x);
    put32(x >> 32);
}

static void locals(void)
{
    int a = 0x11223344;
    signed char c = -2;
    short s = -300;
    unsigned char uc = 200;
    unsigned short us = 0xFEDC;
    long long ll = -2;

    put32(a);
    put32(c);
    put32(s);
    put32(uc);
    put32(us);
    put64(ll);
}

static void pointers(void)
{
    int x = 0;
    int *p = &x;
    char buf[300];
    unsigned sum = 0;
    int i;

    *p = 0x55AA1234;
    put32(x);
    for (i = 0; i < 300; i++) {
        buf[i] = i;
    }
    /* unaligned word loads: some cross a 256-byte boundary of the stack */
    for (i = 0; i < 296; i++) {
        sum = (sum << 1 | sum >> 31) ^ *(unsigned *)(buf + i);
    }
    put32(sum);
    *(unsigned *)(buf + 1) = 0xA1B2C3D4;
    put32(*(unsigned *)buf);
    put32(*(short *)(buf + 3));
}

static void arith(unsigned a, unsigned b, int s)
{
    put32(a + b);
    put32(a - b);
    put32(a & b);
    put32(a | b);
    put32(a ^ b);
    put32(~a);
    put32(-a);
    put32(a + 0x1000);
    put32(a << 1);
    put32(a << 8);
    put32(a << 13);
    put32(a << 31);
    put32(a >> 1);
    put32(a >> 17);
    put32(s >> 3);
    put32(s >> 8);
    put32(s >> 24);
    put32(s >> 31);
    put32((signed char)a);
    put32((unsigned char)a);
    put32((short)a);
    put32((unsigned short)a);
}

static int cmp_signed(int a, int b)
{
    int r = 0;
    if (a < b) {
        r |= 1;
    }
    if (a <= b) {
        r |= 2;
    }
    if (a > b) {
        r |= 4;
    }
    if (a >= b) {
        r |= 8;
    }
    if (a == b) {
        r |= 16;
    }
    if (a != b) {
        r |= 32;
    }
    return r;
}

static int cmp_unsigned(unsigned a, unsigned b)
{
    return (a < b) | (a <= b) << 1 | (a > b) << 2 | (a >= b) << 3 | (a == b) << 4 | (a != b) << 5;
}

static int cmp_const(int a)
{
    return (a < 5) | (a > -3) << 1 | (a == 0) << 2 | (a <= 0x7FFFFFFF) << 3 |
           ((unsigned)a > 4) << 4 | (a < 1 && a > -2) << 5 | (a > 4 || a < -1) << 6;
}

static void compares(void)
{
    int i, j;

    for (i = 0; i < 6; i++) {
        for (j = 0; j < 6; j++) {
            PUT(cmp_signed(vals[i], vals[j]));
            PUT(cmp_unsigned(vals[i], vals[j]));
        }
        PUT(cmp_const(vals[i]));
    }
}

/* Compares as values: in both operands of ? :, with a cast, and in switch. */
static void compare_values(int f, int a, int b, signed char c)
{
    PUT(f ? a > b : c < b);
    put64(f ? (unsigned)(a >= b) : c);
    switch ((int)(a < b)) {
        case 0:
            PUT(10);
            break;
        case 1:
            PUT(11);
            break;
    }
}

/* The low part of a 64-bit value through a pointer. */
static void narrow_stores(long long x)
{
    signed char c[3] = {1, 2, 3};
    short s[3] = {4, 5, 6};
    signed char *pc = c + 1;
    short *ps = s + 1;

    *pc = x;
    *ps = x >> 16;
    PUT(c[0]);
    PUT(c[1]);
    PUT(c[2]);
    put32(s[0]);
    put32(s[1]);
    put32(s[2]);
}

/* Pointers with an increment and an offset, a value that changes in the loop
   that tests it, and tests of 1 bit. */
static void walk(const char *s, int n)
{
    const char *p = s;
    int tens = 0;
    signed char i;

    while (*p) {
        PUT(*p++);
    }
    put32(p - s);
    while (n >= 10) {
        n -= 10;
        tens++;
    }
    put32(tens);
    put32(n);
    for (i = 0; i < 3; i++) {
        PUT(s[i + 1]);
        PUT(s[i] & 1 ? 'x' : 'y');
        PUT(s[i] & 0x40 ? 'x' : 'y');
    }
}

static void ops64(unsigned long long a, unsigned long long b)
{
    long long s = a;

    put64(a + b);
    put64(a - b);
    put64(b - a);
    put64(a ^ b);
    put64(a << 1);
    put64(a << 33);
    put64(b >> 4);
    put64(b >> 40);
    put64(s >> 40);
    PUT((a < b) | (a == b) << 1 | (s < (long long)b) << 2 | (a >= b) << 3);
}

static int add(int a, int b) { return a + b; }

static long long add64(long long a, long long b) { return a + b; }

static int many(int a, int b, int c, int d, long long e, int f)
{
    return a - b + c - d + (int)(e >> 32) - (int)e - f;
}

static int fib(int n) { return n < 2 ? n : fib(n - 1) + fib(n - 2); }

/* locals live across calls */
static int keep(int x)
{
    int a = x + 1;
    int b = add(a, 2);
    long long c = add64(a, b);
    return a + b + (int)c;
}

static void calls(void)
{
    int (*fp)(int, int) = add;

    put32(add(1, 2));
    put64(add64(0x00000000FFFFFFFFLL, 0x0000000100000001LL));
    put32(many(100, 20, 3, 4, 0x0000000700000005LL, 6));
    put32(add(add(1, 2), add(3, add(4, 5))));
    put32(fib(10));
    put32(keep(10));
    put32(fp(7, 8));
}

static int sub(int a, int b) { return a - b; }

static int negate(int a) { return -a; }

static int high_minus(long long a, int b) { return (int)(a >> 32) - b; }

struct triple_t {
    int a, b, c;
};

static struct triple_t make_triple(int a, int b)
{
    struct triple_t t = {a, b, a + b};
    return t;
}

static int sum_list(int n, ...)
{
    __builtin_va_list list;
    int sum = 0;

    __builtin_va_start(list, n);
    while (n-- > 0) {
        sum = (sum << 1) + __builtin_va_arg(list, int);
    }
    __builtin_va_end(list);
    return sum;
}

/* The first argument: a 32-bit value goes in a register, a 64-bit value on the stack. The pointer
   of an indirect call and the argument are both the result of an expression. */
static void first_argument(int i, int n)
{
    static int (*const two[])(int, int) = {add, sub};
    static int (*const one[])(int) = {fib, negate};
    int (*wide)(long long, int) = high_minus;
    struct triple_t t;

    put32(two[i](n + i, n << 2));
    put32(two[i ^ 1](two[i](n, i), one[i](n)));
    put32(one[i ^ 1](one[i](-n)));
    put32((i ? sub : add)(n > i, i == n));
    put32(two[i](n > 2 && i, n));
    put32(wide(0x0000000700000005LL + n, i));
    put32(high_minus((long long)n << 33, two[i](n, i)));
    put32(sum_list(n, i, n, 5));
    t = make_triple(n, i);
    put32(t.a);
    put32(t.b);
    put32(t.c);
}

/* the loop body is longer than a br can jump */
static void long_loop(int n)
{
    unsigned a = 1, b = 2, c = 3, d = 4;
    int i;

    for (i = 0; i < n; i++) {
        a = a + b + c;
        b = b ^ (a << 3);
        c = c - (b >> 2);
        d = d + (a & c);
        a = a | (d << 1);
        b = b + (c ^ d);
    }
    put32(a);
    put32(b);
    put32(c);
    put32(d);
}

static void globals(void)
{
    int i;

    for (i = 0; i < 3; i++) {
        put32(g_zero[i]);
    }
    g_zero[2] = g_int + 1;
    g_int = g_short;
    g_char++;
    g_ll += g_zero[2];
    put32(g_zero[2]);
    put32(g_int);
    put32(g_char);
    put64(g_ll);
}

/* Each + 1 is one 2-byte lea, so that the size of a function body is exact. */
#define ADD4(x)   ((x) + 1 + 1 + 1 + 1)
#define ADD16(x)  ADD4(ADD4(ADD4(ADD4(x))))
#define ADD88(x)  ADD4(ADD4(ADD16(ADD16(ADD16(ADD16(ADD16(x)))))))
#define ADD112(x) ADD4(ADD4(ADD16(ADD88(x))))

/* Forward jumps of 252, 254, 256 and 258 bytes over the body of an if. br reaches 254. */
#define FORWARD(name, add)        \
    static int name(int n, int r) \
    {                             \
        if (n) {                  \
            r = add;              \
        }                         \
        return r;                 \
    }
FORWARD(forward252, ADD112(r) + 1 + 1 + 1)
FORWARD(forward254, ADD4(ADD112(r)))
FORWARD(forward256, ADD4(ADD112(r)) + 1)
FORWARD(forward258, ADD4(ADD112(r)) + 1 + 1)

/* Backward jumps of 254, 256, 258 and 260 bytes to the start of a loop. br reaches 256. */
#define BACKWARD(name, add)       \
    static int name(int n, int r) \
    {                             \
        do {                      \
            r = add;              \
        } while (n-- > 0);        \
        return r;                 \
    }
BACKWARD(backward254, ADD4(ADD88(r)) + 1)
BACKWARD(backward256, ADD4(ADD88(r)) + 1 + 1)
BACKWARD(backward258, ADD4(ADD88(r)) + 1 + 1 + 1)
BACKWARD(backward260, ADD4(ADD88(r)) + 1 + 1 + 1 + 1)

static void jump_range(int n)
{
    put32(forward252(n, 1));
    put32(forward254(n, 1));
    put32(forward256(n, 1));
    put32(forward258(n, 1));
    put32(backward254(n, 1));
    put32(backward256(n, 1));
    put32(backward258(n, 1));
    put32(backward260(n, 1));
}

static int sum4(const char *buf, int a, int b, int c) { return buf[0] + a - b + (c << 4); }

/* Frames around 128 bytes, the limit of lea, with a value next to the arguments of the callee. */
#define FRAME(name, size)                         \
    static int name(int x)                        \
    {                                             \
        int first = x;                            \
        char buf[size];                           \
        int i;                                    \
        for (i = 0; i < (size); i++) {            \
            buf[i] = i + x;                       \
        }                                         \
        x = sum4(buf + 1, x, 2, buf[(size) - 1]); \
        for (i = 0; i < (size); i++) {            \
            x = (x << 1) ^ buf[i];                \
        }                                         \
        return x + first;                         \
    }
FRAME(frame124, 92)
FRAME(frame128, 96)
FRAME(frame132, 100)
FRAME(frame136, 104)
FRAME(frame148, 116)
FRAME(frame332, 300)

static void frame_range(void)
{
    put32(frame124(3));
    put32(frame128(4));
    put32(frame132(5));
    put32(frame136(6));
    put32(frame148(7));
    put32(frame332(8));
}

/* Addresses of locals at q3 - 128 and q3 - 129. lea reaches -128. */
static void local_addresses(void)
{
    char buf[132];
    char *inside = buf + 4;
    char *outside = buf + 3;
    int i;

    for (i = 0; i < 132; i++) {
        buf[i] = i;
    }
    PUT(*inside);
    PUT(*outside);
}

static void nested_loops(int n)
{
    unsigned sum = 1;
    int i, j, k;

    for (i = 0; i < n; i++) {
        for (j = i; j < n; j++) {
            if (j == 3) {
                continue;
            }
            k = 0;
            while (1) {
                sum = (sum << 1) + add(i, j) + k;
                if (++k > j) {
                    break;
                }
                do {
                    sum += k | 1;
                } while (sum & 1);
            }
        }
        if (sum & 0x40000000) {
            break;
        }
    }
    put32(sum);
    put32(i);
}

/* few cases: a list of compares, with a fall through */
static int switch_small(int x)
{
    int r = 0;

    switch (x) {
        case 1:
            r = 10;
            break;
        case 2:
            r = 20;
        case 3:
            r = r + 3;
            break;
        case -1:
            return 99;
        default:
            r = 7;
    }
    return r;
}

/* many cases: a binary search, with jumps that are longer than a br */
static int switch_large(int x)
{
    switch (x) {
        case 0:
            return add(x, 5);
        case 1:
            return add(x, 15);
        case 2:
            return add(x, 25);
        case 3:
            return add(x, 35);
        case 5:
            return add(x, 45);
        case 7:
            return add(x, 55);
        case 10:
            return add(x, 65);
        case 11:
            return add(x, 75);
        case 12:
            return add(x, 85);
        case 20:
            return add(x, 95);
        case 1000:
            return add(x, 105);
        case -5:
            return add(x, 115);
        default:
            break;
    }
    return -1;
}

static void switches(void)
{
    int i;

    for (i = -6; i < 22; i++) {
        PUT(switch_small(i));
        PUT(switch_large(i));
    }
    put32(switch_large(1000));
}

/* Labels as jump targets, as addresses in a table and as values. The code before each label
   holds calls and jumps, so that the label moves. */
static void gotos(int n)
{
    static const void *const targets[] = {&&add_one, &&twice, &&done};
    const void *target;
    int x = 1;
    int i = 0;

again:
    x = add(x, i);
    if (++i < n) {
        goto again;
    }
    if (x > 100) {
        goto out;
    }
    i = 0;
next:
    put32(x);
    target = i < 2 ? targets[i] : &&done;
    i++;
    goto *target;
add_one:
    x = add(x, 1);
    goto next;
twice:
    x = add(x, x);
    goto next;
done:
    put32(add(x, i));
    {
        __label__ inner;
        target = &&inner;
        x = add(x, 2);
        goto *target;
    inner:
        put32(x);
    }
out:
    PUT(i);
}

/* A call just before the return, with 0 and 1 arguments, a recursion, and an
   address of a local, which must stay valid during the call. */
static int last_of_two(int n) { return negate(n + 1); }

static int is_even(int n);

static int is_odd(int n) { return n ? is_even(n - 1) : 0; }

static int is_even(int n) { return n ? is_odd(n - 1) : 1; }

static void put_global(void) { put32(g_int); }

static void change(int *p)
{
    int a = *p;

    put32(add(a, 1));
    put32(add(*p, a));
}

static void with_local(int n)
{
    int local = n + n;

    change(&local);
}

static void last_calls(int n)
{
    int kept = add(n, 3);

    put32(last_of_two(n));
    put32(is_odd(n));
    put32(is_even(n));
    with_local(n);
    if (kept > n) {
        put32(kept);
        put_global();
        return;
    }
    put_global();
}

/* Loops whose test is false the first time, for a known and an unknown value,
   and one that changes both variables of its test. */
static void no_pass(int n, signed char c)
{
    int i;
    int limit = 6;

    for (i = 3; i < 3; i++) {
        PUT('x');
    }
    while (i < n) {
        PUT('y');
        i++;
    }
    for (; c > 0; c--) {
        PUT('z');
    }
    for (i = 0; i < limit; i++) {
        if (i & 1) {
            limit = add(limit, -1);
        }
        put32(limit);
    }
    put32(i);
}

/* A function without calls that needs the bytes of 2 registers. */
static int count_to(const char *s, char end)
{
    int n = 0;

    while (*s && *s != end) {
        s++;
        n++;
    }
    return n;
}
