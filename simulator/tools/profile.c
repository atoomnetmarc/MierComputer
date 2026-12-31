/**
 * @file profile.c
 * @brief Runs a MierComputer EEPROM image on a model of the ISA and counts
 * the executed instructions per opcode and per function.
 *
 * Usage: profile <image.bin> [<program.elf>]
 *
 * image.bin is the EEPROM image from address 0x00800000. program.elf is the
 * same program, linked by miercomputer-tcc with -g and without
 * -Wl,-oformat=binary; its function symbols name the functions. The first
 * byte of the image runs at RUN in the SRAM. UART_RX reads stdin, UART_TX
 * writes stdout. The run stops at HALT, at a read from UART_RX after the end
 * of stdin, or at a reserved encoding. The counts go to stderr.
 *
 * The model follows docs/isa.md and the AT90S1200 platform of its
 * Appendix A, without timing. EEPROM_CS and EEPROM_DATA support READ, for
 * the copy of the program to the SRAM. GPIO reads 0, and LED and GPIO_DIR
 * have no effect.
 *
 * @copyright Marc Ketel
 * SPDX-License-Identifier: Apache-2.0
 */

#include <elf.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* docs/isa.md, A.1 and A.3. */
#define RESET      0x00800000
#define RUN        0x00000004 /* ELF_RUN_ADDR of miercomputer-tcc */
#define MEMORY     0x20000
#define EEPROM_BIT 0x00800000
#define IO_BIT     0x80000000
#define UART_TX    0x00
#define HALT       0x01
#define UART_RX    0x02
#define STATUS     0x03
#define CS         0x08
#define DATA       0x09

enum {
    LDI,
    MOV,
    LD,
    ST,
    ADD,
    ADC,
    OR,
    XOR,
    ROR,
    COM,
    NEG,
    BR,
    BRCS,
    BRCC,
    JALR,
    LEA,
    LDQ,
    STQ,
    KINDS
};

static const char *const names[KINDS] = {"ldi",  "mov",  "ld",   "st",  "add", "adc",
                                         "or",   "xor",  "ror",  "com", "neg", "br",
                                         "brcs", "brcc", "jalr", "lea", "ldq", "stq"};

typedef struct {
    uint32_t start;
    uint32_t size;
    const char *name;
    uint64_t count;
} function_t;

static uint8_t r[16];
static uint8_t carry;
static uint8_t sram[MEMORY];
static uint8_t eeprom[MEMORY];
static uint32_t read_address; /* of the READ instruction */
static uint64_t kinds[KINDS];
static uint64_t pcs[MEMORY / 2];
static int stopped;

static uint32_t quad(int n)
{
    return r[n] | r[n + 1] << 8 | r[n + 2] << 16 | (uint32_t)r[n + 3] << 24;
}

static void set_quad(int n, uint32_t value)
{
    for (int i = 0; i < 4; i++) {
        r[n + i] = (uint8_t)(value >> (8 * i));
    }
}

static uint8_t load(uint32_t address)
{
    int byte;

    if (address & IO_BIT) {
        switch (address & 0xFF) {
            case UART_RX:
                byte = getchar();
                if (byte == EOF) {
                    stopped = 1;
                    return 0;
                }
                return (uint8_t)byte;
            case STATUS:
                byte = getchar();
                return byte != EOF && ungetc(byte, stdin) != EOF;
            case DATA:
                return eeprom[read_address++ % MEMORY];
            default:
                return 0;
        }
    }
    return (address & EEPROM_BIT) ? eeprom[address % MEMORY] : sram[address % MEMORY];
}

static void store(uint32_t address, uint8_t value)
{
    if (address & IO_BIT) {
        if ((address & 0xFF) == UART_TX) {
            putchar(value);
        } else if ((address & 0xFF) == HALT) {
            stopped = 1;
        } else if ((address & 0xFF) == DATA) {
            /* The instruction 03h leaves bits 23-0, because 3 address bytes follow. */
            read_address = read_address << 8 | value;
        }
    } else if (!(address & EEPROM_BIT)) {
        sram[address % MEMORY] = value;
    }
}

/* Executes the instruction at pc and returns the next pc, or stops. */
static uint32_t step(uint32_t pc)
{
    uint8_t b0 = load(pc);
    uint8_t b1 = load(pc + 1);
    int d = b0 & 0x0F;
    int s = b1 & 0x0F;
    int q = b1 & 0x0C;
    unsigned sum;
    uint8_t bit;
    uint32_t next = pc + 2;
    uint32_t target;

    switch (b0 >> 4) {
        case 0x0:
            r[d] = b1;
            kinds[LDI]++;
            break;
        case 0x1:
            r[d] = r[s];
            kinds[MOV]++;
            break;
        case 0x2:
        case 0x3:
            if (b1 & 0xF0) {
                stopped = 2;
                break;
            }
            target = quad(q);
            if (b0 >> 4 == 0x2) {
                r[d] = load(target);
            } else {
                store(target, r[d]);
            }
            kinds[b0 >> 4 == 0x2 ? LD : ST]++;
            break;
        case 0x4:
        case 0x5:
            sum = r[d] + r[s] + (b0 >> 4 == 0x5 ? carry : 0);
            carry = sum >> 8;
            r[d] = (uint8_t)sum;
            kinds[b0 >> 4 == 0x4 ? ADD : ADC]++;
            break;
        case 0x6:
            r[d] |= r[s];
            kinds[OR]++;
            break;
        case 0x7:
            r[d] ^= r[s];
            kinds[XOR]++;
            break;
        case 0x8:
            if (b1 == 0x00) {
                bit = r[d] & 1;
                r[d] = (uint8_t)(carry << 7 | r[d] >> 1);
                carry = bit;
                kinds[ROR]++;
            } else if (b1 == 0x01) {
                r[d] = (uint8_t)~r[d];
                carry = 1;
                kinds[COM]++;
            } else if (b1 == 0x02) {
                r[d] = (uint8_t)-r[d];
                carry = r[d] != 0;
                kinds[NEG]++;
            } else {
                stopped = 2;
            }
            break;
        case 0x9:
            if (d > 2) {
                stopped = 2;
                break;
            }
            if (d == 0 || (d == 1 && carry) || (d == 2 && !carry)) {
                next = pc + 2 * (uint32_t)(int8_t)b1;
            }
            kinds[BR + d]++;
            break;
        case 0xA:
            /* interpreter/main.S: pc is 24 bits wide. */
            target = quad(q) & ~1U;
            set_quad(d, next);
            next = target;
            kinds[JALR]++;
            break;
        case 0xB:
            set_quad((d >> 2) * 4, quad((d & 3) * 4) + (uint32_t)(int8_t)b1);
            kinds[LEA]++;
            break;
        case 0xC:
        case 0xD:
            /* docs/isa.md, A.1: bits 31-24 of the address have no effect. */
            target = (quad((d & 3) * 4) + (uint32_t)(int8_t)b1) & 0xFFFFFF;
            d &= 0xC;
            if (b0 >> 4 == 0xC) {
                for (uint32_t i = 0; i < 4; i++) {
                    r[d + i] = load(target + i);
                }
                kinds[LDQ]++;
            } else {
                for (uint32_t i = 0; i < 4; i++) {
                    store(target + i, r[d + i]);
                }
                kinds[STQ]++;
            }
            break;
        default:
            stopped = 2;
            break;
    }
    if (stopped == 2) {
        fprintf(stderr, "profile: reserved encoding %02x %02x at %06x\n", b0, b1, pc);
    }
    return next & 0xFFFFFF;
}

static void *read_file(const char *path, long *size)
{
    FILE *file = fopen(path, "rb");
    void *data = NULL;

    if (file && fseek(file, 0, SEEK_END) == 0 && (*size = ftell(file)) > 0 &&
        fseek(file, 0, SEEK_SET) == 0) {
        data = malloc((size_t)*size);
        if (data && fread(data, 1, (size_t)*size, file) != (size_t)*size) {
            free(data);
            data = NULL;
        }
    }
    if (file) {
        fclose(file);
    }
    if (!data) {
        fprintf(stderr, "profile: cannot read %s\n", path);
        exit(1);
    }
    return data;
}

/* Returns the function symbols of the ELF file at the addresses where the image runs. */
static function_t *read_functions(const char *path, int *count)
{
    long size;
    uint8_t *elf = read_file(path, &size);
    Elf32_Ehdr *header = (Elf32_Ehdr *)elf;
    Elf32_Shdr *sections = (Elf32_Shdr *)(elf + header->e_shoff);
    uint32_t text = 0;
    function_t *functions = NULL;

    *count = 0;
    for (int i = 0; i < header->e_shnum; i++) {
        const char *name =
            (char *)elf + sections[header->e_shstrndx].sh_offset + sections[i].sh_name;
        if (strcmp(name, ".text") == 0) {
            text = sections[i].sh_addr;
        }
    }
    for (int i = 0; i < header->e_shnum; i++) {
        if (sections[i].sh_type != SHT_SYMTAB) {
            continue;
        }
        Elf32_Sym *symbols = (Elf32_Sym *)(elf + sections[i].sh_offset);
        const char *strings = (char *)elf + sections[sections[i].sh_link].sh_offset;
        int n = (int)(sections[i].sh_size / sizeof(Elf32_Sym));
        functions = calloc((size_t)n, sizeof(function_t));
        for (int j = 0; j < n; j++) {
            if (ELF32_ST_TYPE(symbols[j].st_info) == STT_FUNC && symbols[j].st_size) {
                functions[*count].start = symbols[j].st_value - text + RUN;
                functions[*count].size = symbols[j].st_size;
                functions[*count].name = strings + symbols[j].st_name;
                (*count)++;
            }
        }
    }
    if (!*count) {
        fprintf(stderr, "profile: %s has no function symbols, link it with -g\n", path);
        exit(1);
    }
    return functions;
}

static int by_count(const void *a, const void *b)
{
    uint64_t x = ((const function_t *)a)->count;
    uint64_t y = ((const function_t *)b)->count;

    return (x < y) - (x > y);
}

static void report_functions(const char *path, uint64_t total)
{
    int count;
    function_t *functions = read_functions(path, &count);
    uint64_t named = 0;

    for (int i = 0; i < count; i++) {
        for (uint32_t a = functions[i].start; a < functions[i].start + functions[i].size; a += 2) {
            functions[i].count += pcs[a % MEMORY / 2];
        }
        named += functions[i].count;
    }
    qsort(functions, (size_t)count, sizeof(function_t), by_count);
    fprintf(stderr, "\n%12s %6s  function\n", "count", "%");
    for (int i = 0; i < count && functions[i].count; i++) {
        fprintf(stderr, "%12llu %5.1f%%  %s\n", (unsigned long long)functions[i].count,
                100.0 * (double)functions[i].count / (double)total, functions[i].name);
    }
    fprintf(stderr, "%12llu %5.1f%%  (no function)\n", (unsigned long long)(total - named),
            100.0 * (double)(total - named) / (double)total);
}

int main(int argc, char **argv)
{
    long size;
    uint8_t *image;
    uint32_t pc = RESET;
    uint64_t total = 0;

    if (argc < 2 || argc > 3) {
        fprintf(stderr, "Usage: %s <image.bin> [<program.elf>]\n", argv[0]);
        return 1;
    }
    image = read_file(argv[1], &size);
    memcpy(eeprom, image, size < MEMORY ? (size_t)size : MEMORY);
    free(image);

    while (!stopped) {
        if (!(pc & EEPROM_BIT)) {
            pcs[pc % MEMORY / 2]++;
        }
        pc = step(pc);
        total++;
    }
    fflush(stdout);

    fprintf(stderr, "\n%12s %6s  opcode\n", "count", "%");
    for (int i = 0; i < KINDS; i++) {
        fprintf(stderr, "%12llu %5.1f%%  %s\n", (unsigned long long)kinds[i],
                100.0 * (double)kinds[i] / (double)total, names[i]);
    }
    fprintf(stderr, "%12llu         total\n", (unsigned long long)total);
    if (argc == 3) {
        report_functions(argv[2], total);
    }
    return stopped == 2;
}
