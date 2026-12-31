# Flasher

An AT90S1200 firmware that writes a program to the EEPROM over the UART. It fills an empty EEPROM.

1. Build the flasher and the interpreter:

   ```sh
   make
   make -C ../interpreter
   ```

2. Make a HEX file of an EEPROM image:

   ```sh
   avr-objcopy -I binary -O ihex --change-addresses 0x800000 hello.bin hello.hex
   ```

3. Program `obj/flasher.elf` into the AT90S1200 via ISP.
4. Send the HEX file. The LED goes off when the upload is complete:

   ```sh
   ./send_hex.py <serial port> hello.hex
   ```

5. Program `../interpreter/obj/main.elf` into the AT90S1200 via ISP.
