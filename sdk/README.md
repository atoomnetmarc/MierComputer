# MierComputer SDK

C programs for MierComputer. [miercomputer.h](miercomputer.h) gives the I/O registers and the console functions.

The steps in the [README](../README.md) build everything. Run a program from this folder:

```sh
../simulator/obj/run ../interpreter/obj/main.elf obj/hello.bin
```

The program ends when `main` returns. Ctrl-C stops it at any time.

To add a program, make a folder in `examples` with a `main.c`, and add its name to `EXAMPLES` or `GAMES` in the [Makefile](Makefile). The compiler has no `float` or `double`, no variable-length arrays or `alloca`, and no struct as an argument. There is no C library.

| Program    | Function                                                          |
| ---------- | ----------------------------------------------------------------- |
| `hello`    | Writes "Hello, world!"                                            |
| `calc`     | Calculates with two numbers                                       |
| `atmel`    | Tells a short history of Atmel and the AT90S1200                  |
| `gpio`     | Sets and reads the GPIO pins                                      |
| `bench`    | Measures the speed                                                |
| `blocks`   | Falling-blocks game                                               |
| `ants`     | Game with a column of ants                                        |
| `maze`     | Maze that digs itself                                             |
| `life`     | Conway's Game of Life                                             |
| `derelict` | Search game in a spaceship, for a terminal of 100 x 40 characters |

The games show their keys on the screen.
