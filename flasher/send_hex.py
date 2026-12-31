#!/usr/bin/env python3
# Sends an Intel HEX file to the flasher (flasher.S) or the loader
# (../monitor/loader.c) over a serial port at 9600 baud 8N1, one record at a
# time, and checks the reply of each record: '.' for success, '!' for an error.
# The loader replies after the line end.
#
# Usage: send_hex.py <serial port> <file.hex>
#
# Copyright Marc Ketel
# SPDX-License-Identifier: Apache-2.0

import os
import select
import sys
import termios
import tty

# A record touches at most 2 EEPROM pages, and each WRITE takes at most
# TWC = 6 ms (25LC1024 DS22064B, page 3, Table 1-2).
TIMEOUT = 2.0


def main():
    if len(sys.argv) != 3:
        sys.exit("usage: send_hex.py <serial port> <file.hex>")
    with open(sys.argv[2]) as f:
        records = [line.strip() for line in f if line.strip()]
    port = os.open(sys.argv[1], os.O_RDWR | os.O_NOCTTY)
    tty.setraw(port)
    attributes = termios.tcgetattr(port)
    attributes[2] = (attributes[2] & ~(termios.CSTOPB | termios.PARENB)) | termios.CLOCAL
    attributes[4] = attributes[5] = termios.B9600
    termios.tcsetattr(port, termios.TCSANOW, attributes)
    termios.tcflush(port, termios.TCIOFLUSH)
    for number, record in enumerate(records, 1):
        os.write(port, f"{record}\r\n".encode("ascii"))
        if not select.select([port], [], [], TIMEOUT)[0]:
            sys.exit(f"line {number}: no reply")
        reply = os.read(port, 1)
        if reply != b".":
            sys.exit(f"line {number}: reply {reply!r}")
    print(f"{len(records)} records written")


if __name__ == "__main__":
    main()
