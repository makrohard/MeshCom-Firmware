#!/usr/bin/env python3
"""tty_check.py <test_core binary> <folder>: Serial1 on a terminal line (a pty stands for /dev/ttyUSB0).

The node must switch the line to raw bytes at the speed of Serial1.begin(9600), read what waits there and
write to it.
Control: before the node ran, the fresh line echoes and has another speed."""
import os
import pty
import subprocess
import sys
import termios

master, line = pty.openpty()
before = termios.tcgetattr(line)
if not before[3] & termios.ECHO or before[4] == termios.B9600:
    sys.exit("control failed: the fresh line is already raw or at 9600")
os.write(master, b"$G")
out = subprocess.run([sys.argv[1], f"--dir={sys.argv[2]}", "--clock=sim", f"--serial1={os.ttyname(line)}"],
                     stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, timeout=20, text=True).stdout
after = termios.tcgetattr(line)
if after[3] & (termios.ECHO | termios.ICANON) or after[4] != termios.B9600 or after[5] != termios.B9600:
    sys.exit("the line is not raw at 9600 after the node ran")
if "serial1 $\nserial1 G\n" not in out:
    sys.exit("the node did not read the two waiting bytes")
if b"W" not in os.read(master, 16):
    sys.exit("what the node wrote to the line did not arrive")
