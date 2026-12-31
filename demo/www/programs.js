// The programs of the demo, from sdk/examples. A key is [character, label].
// A program with `riscv` is RISC-V code on the emulator in ../../riscv-emulator.

const ARROWS = [["w", "w up"], ["a", "a left"], ["s", "s down"], ["d", "d right"]];
const QUIT = [["q", "q quit"], ["y", "y yes"]];

export const PROGRAMS = {
  blocks: {
    title: "Blocks",
    text: "Falling blocks. The program plays by itself until you press a key.",
    keys: [["a", "a left"], ["d", "d right"], ["w", "w rotate"], ["s", "s down"], [" ", "space drop"], ["p", "p pause"], ...QUIT],
  },
  ants: {
    title: "Ants",
    text: "Bring crumbs to the nest and stay out of the pits. The program plays by itself until you press a key.",
    keys: [...ARROWS, ["p", "p pause"], ...QUIT],
  },
  maze: {
    title: "Maze",
    text: "A maze that digs itself. The program finds the exit by itself until you press a key.",
    keys: [...ARROWS, ...QUIT],
  },
  derelict: {
    title: "Derelict",
    text: "Find three parts of the escape pod in an empty ship. Press a key to get a ship number, then Enter.",
    columns: 100,
    rows: 40,
    keys: [...ARROWS, ["\r", "Enter"], ["m", "m map"], ["l", "l logbook"], ["1", "1"], ["2", "2"], ["3", "3"], ...QUIT],
  },
  life: { title: "Game of Life", text: "Conway's Game of Life. Any key stops it.", keys: [] },
  calc: {
    title: "Calculator",
    text: "Type two numbers, each with Enter. An empty line stops the program.",
    keys: [],
  },
  atmel: { title: "History of Atmel", text: "A short history of Atmel, the maker of this chip.", keys: [] },
  gpio: {
    title: "GPIO",
    text: "Sets the free pins PB0 to PB4 and reads them back. An empty line stops the program.",
    keys: [],
  },
  hello: { title: "Hello, world!", text: "The smallest example. The red LED goes off when the program stops.", keys: [] },
  "riscv-hello": {
    title: "RISC-V Hello, world!",
    text: "Slow, but I can! This tiny 8-bit chip pretends to be a 32-bit RISC-V processor, just to say hello.",
    keys: [],
    riscv: "Hello, world!",
  },
  "riscv-calc": {
    title: "RISC-V Calculator",
    text: "Slow, but I can! This tiny 8-bit chip pretends to be a 32-bit RISC-V processor, at about 190 instructions per second. Type two numbers, each with Enter, and watch it think. An empty line stops the program.",
    keys: [],
    riscv: "calculator",
  },
};
