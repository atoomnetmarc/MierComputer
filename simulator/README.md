# Simulator

Runs MierComputer in [simavr](https://github.com/buserror/simavr/tree/EOL), with models of the memories and the UART. `make` in the root of the project builds these tools:

| Command                                    | Function                                                    |
| ------------------------------------------ | ----------------------------------------------------------- |
| `obj/run <main.elf> <image.bin>`           | Runs a program, with the UART on the terminal               |
| `obj/bench <main.elf> <image.bin>`         | Measures the instructions per second                        |
| `obj/profile <image.bin> [<program.elf>]`  | Counts the instructions per opcode and per function         |

`<main.elf>` is `../interpreter/obj/main.elf`. The top of each file in [tools](tools) gives the details.

`make check SIMAVR=<simavr>/simavr TCC=<tinycc>/miercomputer-tcc` runs the tests. Without `TCC`, it skips the tests of the compiler and the monitor.

The models do not check the timing of the datasheets.
