# MierComputer Instruction Set Architecture

MierComputer is an 8-bit load/store instruction set with fixed 2-byte instructions. It has 14 instructions. Each instruction maps to one or a few AVR instructions or to one memory access. An interpreter on a small AVR, such as the AT90S1200, therefore stays small.

This document specifies the instruction set architecture (ISA). The memory map and I/O addresses belong to the platform. [Appendix A](#appendix-a-platform-at90s1200) gives the AT90S1200 platform.

## 1. Programmer's Model

| State        | Width  | Description                                         |
| ------------ | ------ | --------------------------------------------------- |
| `r0` - `r15` | 8 bit  | General-purpose registers                           |
| `pc`         | 32 bit | Program counter, address of the current instruction |
| `C`          | 1 bit  | Carry flag                                          |

### 1.1 Register Quads

Four consecutive registers form a 32-bit quad. Pointers and jump targets are quads.

| Quad | Registers     | Number in encoding |
| ---- | ------------- | ------------------ |
| `q0` | `r0` - `r3`   | 0                  |
| `q1` | `r4` - `r7`   | 4                  |
| `q2` | `r8` - `r11`  | 8                  |
| `q3` | `r12` - `r15` | 12                 |

A quad is little-endian: the lowest-numbered register holds bits 7-0. `Q[n]` in this document is the 32-bit value of the quad that starts at register `n`.

### 1.2 Address Space

The address space is flat and 32 bits wide. It holds code, data and I/O. Memory is byte-addressed and little-endian. The platform defines which addresses are RAM, ROM and I/O.

> **Rationale:** A 32-bit address space matches the 4-byte pointers of C compilers such as TinyCC. A small platform decodes only the address bits it needs.

### 1.3 Reset

At reset, `pc` holds the platform reset vector. The values of the registers and `C` are unspecified.

## 2. Instruction Format

Every instruction is 2 bytes. Instructions are 2-byte aligned.

```
 address pc              address pc+1
+--------+--------+     +----------------+
| opcode |   rd   |     |      data      |
+--------+--------+     +----------------+
  7    4   3    0         7              0
```

| Field    | Bits             | Description                                         |
| -------- | ---------------- | --------------------------------------------------- |
| `opcode` | byte 0, bits 7-4 | Instruction                                         |
| `rd`     | byte 0, bits 3-0 | Destination register, quad, quads, or condition     |
| `data`   | byte 1           | Source register, quad, immediate, sub-op, or offset |

When `data` holds a register (`rs`) or a quad (`qs`), bits 7-4 are 0.

### 2.1 Opcode Map

| opcode | Mnemonic | `rd` field | `data` field |
| ------ | -------- | ---------- | ------------ |
| 0x0    | `ldi`    | rd         | imm8         |
| 0x1    | `mov`    | rd         | rs           |
| 0x2    | `ld`     | rd         | qs           |
| 0x3    | `st`     | rs         | qs           |
| 0x4    | `add`    | rd         | rs           |
| 0x5    | `adc`    | rd         | rs           |
| 0x6    | `or`     | rd         | rs           |
| 0x7    | `xor`    | rd         | rs           |
| 0x8    | `unary`  | rd         | sub-op       |
| 0x9    | `br`     | cond       | off8         |
| 0xA    | `jalr`   | qd         | qs           |
| 0xB    | `lea`    | qd, qs     | imm8         |
| 0xC    | `ldq`    | qd, qs     | imm8         |
| 0xD    | `stq`    | qd, qs     | imm8         |
| 0xE    | reserved |            |              |
| 0xF    | reserved |            |              |

Opcodes 0x4 - 0x7 are the operations on two registers: bit 1 selects arithmetic (0) or logic (1), bit 0 selects the operation.

### 2.2 Reserved Encodings

These encodings are reserved:

- opcodes 0xE - 0xF
- a quad field that is not 0, 4, 8 or 12
- a nonzero upper nibble in a `data` field that holds `rs` or `qs`
- an unlisted `cond` or sub-op value

The behavior of a reserved encoding is unspecified.

> **Rationale:** An interpreter with a budget of a few hundred AVR words cannot afford to check for illegal instructions. Opcodes 0xE - 0xF are free for extensions.

## 3. Carry Flag

Each instruction changes `C` exactly as the AVR instruction in the "AVR" column does. Instructions without an AVR equivalent leave `C` unchanged.

| Instruction                     | AVR   | `C` after the instruction  | Source (0856L) |
| ------------------------------- | ----- | -------------------------- | -------------- |
| `ld`, `st`, `ldq`, `stq`        | -     | unchanged                  | -              |
| `br`, `jalr`, `lea`             | -     | unchanged                  | -              |
| `ldi`                           | `ldi` | unchanged                  | 73, page 115   |
| `mov`                           | `mov` | unchanged                  | 79, page 123   |
| `or`                            | `or`  | unchanged                  | 86, page 132   |
| `xor`                           | `eor` | unchanged                  | 58, page 91    |
| `add`                           | `add` | carry out of bit 7         | 6, page 32     |
| `adc`                           | `adc` | carry out of bit 7         | 5, page 30     |
| `unary ror`                     | `ror` | old bit 0 of `rd`          | 96, page 145   |
| `unary com`                     | `com` | 1                          | 48, page 76    |
| `unary neg`                     | `neg` | 1 when the result is not 0 | 84, page 129   |

Source: Atmel AVR Instruction Set Manual 0856L (11/2016), section number and page. Each section has a subsection "Status Register (SREG) and Boolean Formula".

> **Rationale:** An interpreter on AVR gets `C` from SREG without extra code. An unsigned compare is a subtraction (section 4.3): `C` is 1 when `a` >= `b`. Signed compare does not need N and V flags: flip bit 7 of the most significant bytes with `xor`, then compare unsigned.

## 4. Integer Computational Instructions

### 4.1 `ldi` - Load Immediate

Synopsis: Load an 8-bit constant into a register.

Mnemonic: `ldi rd, imm8`

Encoding: `0x0 | rd`, `imm8`

Operation:

```c
r[rd] = imm8;
```

### 4.2 `mov` - Move

Synopsis: Copy a register.

Mnemonic: `mov rd, rs`

Encoding: `0x1 | rd`, `rs`

Operation:

```c
r[rd] = r[rs];
```

### 4.3 `add`, `adc` - Arithmetic

Synopsis: Add a register, without or with carry.

Mnemonic: `add rd, rs`, `adc rd, rs`

Encoding: `0x4 | rd`, `rs` / `0x5 | rd`, `rs`

Operation:

```c
add: r[rd] = r[rd] + r[rs];
adc: r[rd] = r[rd] + r[rs] + C;
```

> **Note:** A multi-byte add is `add` on the lowest byte and `adc` on the other bytes. A shift left is `add rd, rd`. A rotate left through carry is `adc rd, rd`.

> **Note:** A subtraction `a - b` is `a + ~b + 1`. `com` on each byte of `b` gives `~b`, and the last `com` sets `C` to 1, the `+ 1`. `adc` on all bytes then gives `a - b`, with `C` = 1 when there is no borrow (`a` >= `b`, unsigned). A constant `k` needs no `com`: `ldi` loads `-k`, and `add` and `adc` add it.

### 4.4 `or`, `xor` - Logic

Synopsis: Bitwise logic with a register.

Mnemonic: `or rd, rs`, `xor rd, rs`

Encoding: `0x6 | rd`, `rs` / `0x7 | rd`, `rs`

Operation:

```c
or:  r[rd] = r[rd] | r[rs];
xor: r[rd] = r[rd] ^ r[rs];
```

> **Note:** `a & b` is `~(~a | ~b)`: `com`, `or`, `com`.

### 4.5 `unary` - Unary Operations

Synopsis: Do a one-operand operation on a register. The `data` byte selects the operation.

Mnemonic: `ror rd`, `com rd`, `neg rd`

Encoding: `0x8 | rd`, `sub-op`

| sub-op | Mnemonic | Operation                                                 |
| ------ | -------- | --------------------------------------------------------- |
| 0x00   | `ror rd` | `c = r[rd] & 1; r[rd] = (C << 7) \| (r[rd] >> 1); C = c;` |
| 0x01   | `com rd` | `r[rd] = ~r[rd]; C = 1;`                                  |
| 0x02   | `neg rd` | `r[rd] = -r[rd]; C = (r[rd] != 0);`                       |

> **Rationale:** One opcode holds all one-operand operations. Sub-op values 0x03 - 0xFF are free for extensions.

> **Note:** A logical shift right is `ror` with `C` = 0 first, for example after `add` of a register that holds 0 to itself. An arithmetic shift right is `ror` with `C` = bit 7 first: `mov` of the byte to a scratch register and `add` of it to itself.

### 4.6 `lea` - Load Effective Address

Synopsis: Add a signed 8-bit constant to a quad and write the sum to a quad.

Mnemonic: `lea qd, qs, imm8`

Encoding: `0xB | qd | qs >> 2`, `imm8`. `rd` bits 3-2 hold `qd` / 4, bits 1-0 hold `qs` / 4.

Operation:

```c
Q[qd] = Q[qs] + (int8_t)imm8;
```

`C` is unchanged. `qd` and `qs` can be the same quad.

> **Rationale:** `lea` is the only 32-bit addition in 1 instruction. A compiler uses it to:
>
> - add a small constant to a counter or a pointer
> - copy a quad (`imm8` = 0)
> - move the stack pointer
> - get the address of a local variable that `ldq` and `stq` cannot access directly, such as a byte or an array
>
> Without `lea`, a copy is 4 `mov`, and an addition is 4 `add`/`adc` plus the `ldi` of the constant. `lea` keeps `C`, so an address computation does not change `C`.

## 5. Control Transfer Instructions

### 5.1 `br` - Branch

Synopsis: Branch relative to `pc` when the condition is true.

Mnemonic: `br off` (always), `brcs off` (C set), `brcc off` (C clear)

Encoding: `0x9 | cond`, `off8`

| cond | Mnemonic | Condition |
| ---- | -------- | --------- |
| 0x0  | `br`     | always    |
| 0x1  | `brcs`   | `C == 1`  |
| 0x2  | `brcc`   | `C == 0`  |

Operation:

```c
if (condition)
    pc = pc + 2 * (int8_t)off8;
else
    pc = pc + 2;
```

The range is -256 to +254 bytes from the `br` instruction. `br 0` is an infinite loop.

### 5.2 `jalr` - Jump And Link Register

Synopsis: Jump to the address in a quad and save the return address in a quad.

Mnemonic: `jalr qd, qs`

Encoding: `0xA | qd`, `qs`

Operation:

```c
t = Q[qs] & ~1;
Q[qd] = pc + 2;
pc = t;
```

The instruction reads `qs` before it writes `qd`, so `qd` and `qs` can be the same quad.

| Use    | Code                                                   |
| ------ | ------------------------------------------------------ |
| Call   | `jalr q3, q2` (target in `q2`, return address in `q3`) |
| Return | `jalr q3, q3`                                          |
| Jump   | `jalr qd, qs` with a `qd` that holds no live value     |

> **Rationale:** One instruction covers call, return, indirect call and far jump. The interpreter does no memory access for any of them. MierComputer has no register that discards writes (such as `x0` in RISC-V), so every `jalr` writes a quad.

## 6. Load and Store Instructions

### 6.1 `ld` - Load Byte

Synopsis: Load a byte from memory.

Mnemonic: `ld rd, (qs)`

Encoding: `0x2 | rd`, `qs`

Operation:

```c
r[rd] = mem[Q[qs]];
```

### 6.2 `st` - Store Byte

Synopsis: Store a byte to memory.

Mnemonic: `st rs, (qs)`

Encoding: `0x3 | rs`, `qs`

Operation:

```c
mem[Q[qs]] = r[rs];
```

> **Note:** Loads and stores to I/O addresses act on the platform's devices. Stores to read-only memory have no effect.

> **Note:** `lea qs, qs, 1` steps to the next byte and keeps `C`.

### 6.3 `ldq`, `stq` - Load and Store Quad

Synopsis: Load a quad from memory or store it to memory, at an offset from a pointer.

Mnemonic: `ldq qd, qs, imm8`, `stq qd, qs, imm8`

Encoding: `0xC | qd | qs >> 2`, `imm8` / `0xD | qd | qs >> 2`, `imm8`. The fields are those of `lea` (section 4.6).

Operation:

```c
a = Q[qs] + (int8_t)imm8;
ldq: Q[qd] = mem32[a];
stq: mem32[a] = Q[qd];
```

`mem32[a]` is the 4 bytes at `a` to `a + 3`, little-endian. `a` needs no alignment. `C` is unchanged. `qd` and `qs` can be the same quad. The platform defines which addresses `ldq` and `stq` can access.

> **Rationale:** A compiler keeps most variables in memory, so a program loads and stores quads often. One `ldq` replaces a `lea` and 4 `ld`, and sends the address to the memory once.

## 7. Code Examples

32-bit add, `q1 = q1 + q2`:

```
add r4, r8
adc r5, r9
adc r6, r10
adc r7, r11
```

32-bit subtract, `q1 = q1 - q2`, with `q2` changed to `~q2`:

```
com r8
com r9
com r10
com r11
adc r4, r8
adc r5, r9
adc r6, r10
adc r7, r11
```

32-bit load, `q1 = mem[q2]`, with `q2` at the last byte afterwards:

```
ld r4, (q2)
lea q2, q2, 1
ld r5, (q2)
lea q2, q2, 1
ld r6, (q2)
lea q2, q2, 1
ld r7, (q2)
```

The same from RAM, without a change of `q2`:

```
ldq q1, q2, 0
```

Far call to `f`:

```
ldi r8,  f & 0xff
ldi r9,  (f >> 8) & 0xff
ldi r10, (f >> 16) & 0xff
ldi r11, f >> 24
jalr q3, q2
```

## Appendix A. Platform: AT90S1200

### A.1 Memory Map

Address bit 31 selects I/O (1) or memory (0).

- **Memory:** bit 23 selects the EEPROM (1) or the SRAM (0). Bits 30-24 and 22-17 are ignored, so the other addresses below 0x80000000 are aliases of the memory ranges below.
- **I/O:** address bits 30-8 are ignored. In bits 7-0, only the addresses in A.2 are defined; the others are reserved.
- **Instruction fetch:** uses address bits 23-0.

| Address                 | Size          | Device | Access                        |
| ----------------------- | ------------- | ------ | ----------------------------- |
| 0x00000000 - 0x0001FEFF | 128 KiB - 256 | SRAM   | read, write, execute          |
| 0x0001FF00 - 0x0001FFFF | 256           | SRAM   | reserved: UART receive buffer |
| 0x00800000 - 0x0081FFFF | 128 KiB       | EEPROM | read, execute                 |
| 0x80000000 - 0xFFFFFFFF |               | I/O    | see A.2                       |

`ldq` and `stq` access the memory only, and ignore address bits 31-24. A `stq` to the EEPROM has no effect. The behavior of an access that starts in one memory and ends in the other is unspecified.

Code in the SRAM runs faster than code in the EEPROM.

### A.2 I/O Registers

| Address    | Name          | Access      | Description                                                                                                                                       |
| ---------- | ------------- | ----------- | ------------------------------------------------------------------------------------------------------------------------------------------------- |
| 0xFF000000 | `UART_TX`     | write       | Send one byte                                                                                                                                     |
| 0xFF000001 | `HALT`        | write       | Stop execution, switch the LED off and deselect the EEPROM                                                                                        |
| 0xFF000002 | `UART_RX`     | read        | Receive one byte. Waits when no byte is available. Clears `UART_STATUS` bit 1                                                                     |
| 0xFF000003 | `UART_STATUS` | read        | Bit 0 is 1 when a received byte is available. Bit 1 is 1 after a received byte is lost because the buffer is full                                 |
| 0xFF000004 | `LED`         | write       | Bit 0 switches the LED on (1) or off (0). The LED is on after reset                                                                               |
| 0xFF000008 | `EEPROM_CS`   | write       | A write of any value deselects the EEPROM and selects it again. Ends the open EEPROM read                                                         |
| 0xFF000009 | `EEPROM_DATA` | read, write | A write sends one byte to the EEPROM. A read clocks one byte in from the EEPROM                                                                   |
| 0xFF000010 | `GPIO`        | read, write | Bits 4-0 are GPIO4 - GPIO0. A write sets the level of an output and the pull-up of an input (1 = on). A read gives the pin levels; bits 7-5 are 0 |
| 0xFF000011 | `GPIO_DIR`    | write       | Bits 4-0 set the direction of GPIO4 - GPIO0: 1 output, 0 input. After reset, all 5 are inputs without pull-up                                     |

`EEPROM_CS` and `EEPROM_DATA` give raw access to the EEPROM, a 25LC1024 in SPI mode. The program sends each EEPROM instruction itself. For example, it writes a page in these steps:

1. Write Enable (06h).
2. WRITE (02h) of up to one 256-byte page. The EEPROM needs no erase.
3. Read Status Register (05h), until the Write-In-Process bit (WIP) is 0 and the write cycle ends.

These rules apply to the raw access:

- An `EEPROM_DATA` access needs the EEPROM selected.
- Within one selection, the writes come before the reads, as in each EEPROM instruction.
- The program runs from SRAM. The interpreter opens an EEPROM read for instruction fetch from the EEPROM and for `ld` from it, and a write to `EEPROM_CS` ends that read.
- The program waits until WIP is 0 before a jump or an `ld` to an EEPROM address, because that opens a new EEPROM read.

The interpreter is in [interpreter](../interpreter), the schematic in [hardware](../hardware).

### A.3 Reset Vector

The reset vector is 0x00800000, the first byte of the EEPROM.
