#!/usr/bin/env python3
# Uploads a program with ../flasher/send_hex.py to the loader in simavr, over
# a pseudo-terminal as the serial port, and starts it. The program writes HALT,
# which ends the runner.
#
# Usage: test_send_hex.py <run> <main.elf> <boot_loader.bin> <send_hex.py>
#
# Copyright Marc Ketel
# SPDX-License-Identifier: Apache-2.0

import os
import pty
import select
import subprocess
import sys
import tempfile
import tty

TIMEOUT = 30
# ldi q0, 0xFF000001; st r0, q0 (docs/isa.md, 4 and A.2), at 0x00002000.
PROGRAM = bytes([0x00, 0x01, 0x01, 0x00, 0x02, 0x00, 0x03, 0xFF, 0x30, 0x00])


def record(address, kind, data):
    body = bytes([len(data), address >> 8, address & 0xFF, kind]) + data
    return f":{(body + bytes([-sum(body) & 0xFF])).hex().upper()}\n"


def read(fd):
    if not select.select([fd], [], [], TIMEOUT)[0]:
        sys.exit("send_hex: the loader does not answer")
    data = os.read(fd, 256)
    if not data:
        sys.exit("send_hex: the runner stopped")
    return data


def upload(runner, send_hex, hex_file):
    """Connects send_hex.py to the runner until it exits."""
    master, slave = pty.openpty()
    tty.setraw(slave)
    sender = subprocess.Popen([sys.executable, send_hex, os.ttyname(slave), hex_file])
    while sender.poll() is None:
        for fd in select.select([master, runner.stdout], [], [], 0.1)[0]:
            if fd == master:
                os.write(runner.stdin.fileno(), os.read(master, 256))
            else:
                os.write(master, read(runner.stdout.fileno()))
    if sender.returncode:
        sys.exit("send_hex: the upload failed")


def main():
    run, firmware, image, send_hex = sys.argv[1:]
    runner = subprocess.Popen([run, firmware, image], stdin=subprocess.PIPE, stdout=subprocess.PIPE, bufsize=0)
    try:
        runner.stdin.write(b"\r")
        output = b""
        while b"MierComputer loader\r\n" not in output:
            output += read(runner.stdout.fileno())
        with tempfile.NamedTemporaryFile("w", suffix=".hex") as f:
            f.write(record(0x2000, 0, PROGRAM) + record(0, 1, b""))
            f.flush()
            upload(runner, send_hex, f.name)
        runner.stdin.write(b"g 2000\r")
        if runner.wait(TIMEOUT):
            sys.exit("send_hex: the program does not write HALT")
    finally:
        runner.kill()
    print("OK: send_hex test")


if __name__ == "__main__":
    main()
