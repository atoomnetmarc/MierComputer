# Monitor

- The boot stage runs at reset. It starts the loader when you press Enter within about 1.5 s, and otherwise the program in the EEPROM.
- The loader receives a program as Intel HEX over the UART and starts it.
- The monitor shows and changes memory.

`make` in the root of the project builds them. The [flasher](../flasher/README.md) writes the boot stage and the loader, `obj/boot_loader.bin`. [layout.h](layout.h) gives the memory layout.

## Upload a Program

A program for the EEPROM links at the program slot, `0x00804000`:

```sh
miercomputer-tcc -nostdlib -static -Wl,-oformat=binary -Wl,-Ttext=0x00804000 -I../sdk -o prog.bin prog.c ../sdk/miercomputer.c miercomputer-libtcc1.a
avr-objcopy -I binary -O ihex --change-addresses 0x804000 prog.bin prog.hex
```

Reset the AT90S1200, press Enter and send the file. After the next reset, the program starts:

```sh
../flasher/send_hex.py <serial port> prog.hex
```

## Start the Monitor

Send the monitor to the loader, and type `g 18000`:

```sh
avr-objcopy -I binary -O ihex --change-addresses 0x01018000 obj/monitor.bin monitor.hex
../flasher/send_hex.py <serial port> monitor.hex
```

The high byte `01` has no effect on the address. It makes avr-objcopy write the record type that the loader reads.

`?` shows the commands.
