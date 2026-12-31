# MierComputer

MierComputer is an 8-bit load/store instruction set with 14 fixed 2-byte instructions and a flat 32-bit address space. Each instruction maps to one AVR instruction or one memory access, so an interpreter fits in the 512 flash words of an AT90S1200.

The AT90S1200 platform runs the interpreter at 5 V and 12 MHz. It has:

- a 128 KiB SPI EEPROM (25LC1024) and a 128 KiB SPI/SQI SRAM (23LC1024), which both hold code
- a serial port (UART) in software
- a status LED and 5 general-purpose I/O (GPIO) pins

A TinyCC backend compiles C to MierComputer.

## Quickstart

The [browser demo](demo/README.md) runs the games on a simulated AT90S1200, with the board and a terminal on one page.

![The blocks game in a terminal](docs/MierComputer-running-blocks-game.png)

Prerequisites: `avr-gcc`, `avr-ld` and `avr-objdump` on `PATH`, and two checkouts next to `MierComputer`:

- `simavr`: the `EOL` branch of [simavr](https://github.com/buserror/simavr/tree/EOL), which has the at90s1200 core.
- `tinycc`: the `miercomputer` branch of [tinycc](https://github.com/atoomnetmarc/tinycc/tree/miercomputer).

From the directory containing these three:

```sh
make -C simavr/simavr
(cd tinycc && ./configure && make miercomputer-tcc miercomputer-libtcc1.a)
make -C MierComputer
MierComputer/simulator/obj/run MierComputer/interpreter/obj/main.elf MierComputer/sdk/obj/blocks.bin
```

The game uses `a`, `d`, `s`, `w`, space and `q`; Ctrl-C stops the runner.

## Build and Test

| Command         | Function                                |
| --------------- | --------------------------------------- |
| `make`          | Builds each part                        |
| `make check`    | Runs the tests in simavr                |
| `make -j check` | Runs the tests in parallel              |
| `make bench`    | Measures the instructions per second    |
| `make lint`     | Runs clang-format and clang-tidy        |

These variables set other locations. The paths are absolute.

- `SIMAVR`: the `simavr` directory of a built simavr checkout.
- `TCC`: the compiler `miercomputer-tcc`.
- `RVE`: a checkout of the [RISC-V emulator library](https://github.com/atoomnetmarc/RISC-V-emulator). The build includes the RISC-V emulator only when `RVE` is set.

`make -C interpreter` and `make -C flasher` build only the AT90S1200 firmware and need only the AVR tools.

## Parts

The [ISA specification](docs/isa.md) is the reference for programs, with the memory map and the I/O registers. The comments in the source code describe the design.

| Folder                             | Contents                                                                                  |
| ---------------------------------- | ----------------------------------------------------------------------------------------- |
| [interpreter](interpreter)         | The AT90S1200 firmware that runs MierComputer                                             |
| [sdk](sdk)                         | C programs: examples and games                                                            |
| [monitor](monitor)                 | The boot stage, the loader for programs over the UART, and the monitor                     |
| [flasher](flasher)                 | The AT90S1200 firmware that writes a program to the EEPROM                                |
| [simulator](simulator)             | Runs, tests and measures programs in simavr                                               |
| [riscv-emulator](riscv-emulator)   | Runs RISC-V programs on MierComputer                                                      |
| [demo](demo)                       | The browser demo                                                                          |
| [hardware](hardware)               | The KiCad schematic and PCB, with the schematic as [PDF](hardware/miercomputer.pdf)       |

[![License](https://img.shields.io/badge/License-Apache%202.0-blue.svg)](https://opensource.org/licenses/Apache-2.0)
