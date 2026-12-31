# RISC-V Emulator for MierComputer

The [RISC-V emulator library](https://github.com/atoomnetmarc/RISC-V-emulator), compiled with `miercomputer-tcc`, runs RV32IM code on MierComputer. The AT90S1200 interprets MierComputer, and MierComputer emulates RV32IM, at about 190 RISC-V instructions per second.

The RISC-V programs are `hello`, `calc`, `atmel`, `gpio` and `bench` of the [SDK](../sdk/README.md). They use the same source as the MierComputer programs.

The build needs clang, ld.lld, llvm-objcopy and a checkout of the library:

```sh
make TCC=<tinycc>/miercomputer-tcc RVE=<RISC-V-emulator>
../simulator/obj/run ../interpreter/obj/main.elf obj/calc.bin
```

A RISC-V program has 4 KiB of RAM and cannot have initialized variables.
