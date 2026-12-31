#!/usr/bin/env python3
"""Listing of a miercomputer-tcc object file: the C source lines with the
instructions that the backend generates for them.

Usage: lss.py <object.o> <source.c>

The object file comes from miercomputer-tcc -gdwarf -c. Addresses are
offsets in .text. A relocation shows as <symbol+addend>. The source lines
come from the DWARF line table that readelf decodes.

Copyright Marc Ketel
SPDX-License-Identifier: Apache-2.0
"""

import re
import struct
import subprocess
import sys

OPS = ["ldi", "mov", "ld", "st", "add", "adc", "or", "xor", "unary", "br", "jalr", "lea", "ldq", "stq"]
UNARY = ["ror", "com", "neg"]
BR = ["br", "brcs", "brcc"]
R_MIERCOMPUTER_LDI32 = 2
R_MIERCOMPUTER_LDI24 = 3


def cstr(table, offset):
    return table[offset : table.index(b"\0", offset)].decode()


def read_elf(path):
    """Returns .text, its function symbols and its relocations."""
    data = open(path, "rb").read()
    shoff = struct.unpack_from("<I", data, 0x20)[0]
    shentsize, shnum, shstrndx = struct.unpack_from("<HHH", data, 0x2E)
    secs = [struct.unpack_from("<10I", data, shoff + i * shentsize) for i in range(shnum)]
    body = [data[s[4] : s[4] + s[5]] for s in secs]
    names = [cstr(body[shstrndx], s[0]) for s in secs]
    text_index = names.index(".text")
    symtab = names.index(".symtab")
    strtab = body[secs[symtab][6]]

    syms = []
    for i in range(0, len(body[symtab]), 16):
        name, value, size, info, _, shndx = struct.unpack_from("<IIIBBH", body[symtab], i)
        name = cstr(strtab, name) if name else names[shndx] if shndx < shnum else ""
        syms.append((name, value, info & 15, shndx))
    funcs = sorted((v, n) for n, v, t, x in syms if t == 2 and x == text_index)

    relocs = {}
    for i, s in enumerate(secs):
        if s[1] == 9 and s[7] == text_index:  # SHT_REL for .text
            for j in range(0, len(body[i]), 8):
                offset, info = struct.unpack_from("<II", body[i], j)
                relocs[offset] = (info & 255, syms[info >> 8])
    return body[text_index], funcs, relocs, text_index


def read_lines(path):
    """Returns {address: [line, ...]} from the DWARF line table."""
    out = subprocess.run(
        ["readelf", "--debug-dump=decodedline", path], capture_output=True, text=True, check=True
    ).stdout
    lines = {}
    for m in re.finditer(r"^\S+\s+(\d+)\s+(0x[0-9a-f]+|0)\b", out, re.M):
        lines.setdefault(int(m.group(2), 0), []).append(int(m.group(1)))
    return lines


def symbolic(value, sym, funcs, text_index):
    """<symbol+addend>; a target in .text shows as the function that holds it."""
    name, _, _, shndx = sym
    if shndx == text_index and not any(n == name for _, n in funcs):
        start, name = max((f for f in funcs if f[0] <= value), default=(0, ".text"))
        value -= start
    return "<%s%s>" % (name, "+0x%x" % value if value else "")


def disassemble(addr, op, data):
    code, rd = op >> 4, op & 15
    mnemonic = OPS[code] if code < len(OPS) else ".byte"
    if code == 0:
        return "ldi r%d, 0x%02x" % (rd, data)
    if code in (2, 3):
        return "%s r%d, (q%d)" % (OPS[code], rd, data // 4)
    if code == 8:
        return "%s r%d" % (UNARY[data] if data < len(UNARY) else "unary ?", rd)
    if code == 9:
        return "%s 0x%x" % (BR[rd] if rd < len(BR) else "br ?", addr + 2 * (data - 256 * (data > 127)))
    if code == 10:
        return "jalr q%d, q%d" % (rd // 4, data // 4)
    if code in (11, 12, 13):
        return "%s q%d, q%d, %d" % (mnemonic, rd // 4, rd & 3, data - 256 * (data > 127))
    if mnemonic == ".byte":
        return ".byte 0x%02x, 0x%02x" % (op, data)
    return "%s r%d, r%d" % (mnemonic, rd, data)


def main():
    obj, src = sys.argv[1:3]
    text, funcs, relocs, text_index = read_elf(obj)
    lines = read_lines(obj)
    source = open(src).read().split("\n")
    labels = dict(funcs)

    for addr in range(0, len(text), 2):
        if addr in labels:
            print("\n%08x <%s>:" % (addr, labels[addr]))
        for line in lines.get(addr, []):
            print("; %s:%d  %s" % (src, line, source[line - 1].strip()))
        op, data = text[addr], text[addr + 1]
        asm = disassemble(addr, op, data)
        comment = ""
        if op >> 4 == 0 and addr >= 4 and relocs.get(addr - 4, (0,))[0] == R_MIERCOMPUTER_LDI24:
            # the last of 3 ldi: the high byte of the address has no effect
            value = sum(text[addr - 3 + 2 * i] << 8 * i for i in range(3))
            comment = "  ; q%d = %s" % (op >> 2 & 3, symbolic(value, relocs[addr - 4][1], funcs, text_index))
        elif op >> 4 == 0 and addr >= 6 and (op & 3) == 3:
            # the last of 4 ldi into the bytes of one quad
            start = addr - 6
            if all(text[start + 2 * i] == (op & 12) + i for i in range(4)):
                value = sum(text[start + 2 * i + 1] << 8 * i for i in range(4))
                reloc = relocs.get(start)
                if reloc and reloc[0] == R_MIERCOMPUTER_LDI32:
                    comment = "  ; q%d = %s" % (op >> 2 & 3, symbolic(value, reloc[1], funcs, text_index))
                else:
                    comment = "  ; q%d = 0x%08x" % (op >> 2 & 3, value)
        print(("%8x:  %02x %02x   %-16s%s" % (addr, op, data, asm, comment)).rstrip())


main()
