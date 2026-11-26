#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Sends one packet with a distinct value in each byte so that pressing the
# CPU/GPU/AMB button shows which byte each mode reads.
#   byte1=11 byte2=22 byte3=33 byte4=44 byte5=55 byte6=66 byte7=77 byte8=88
# Stop the service first: sudo systemctl stop ant-display.service
import os, sys, time

dev = sys.argv[1] if len(sys.argv) > 1 else "/dev/hidraw0"
fd = os.open(dev, os.O_RDWR)
pkt = bytearray(64)
pkt[0] = 0x02
for i in range(1, 9):
    pkt[i] = 11 * i
print("Sending 02 0b 16 21 2c 37 42 4d 58 ... for 60s.")
print("Press the button through CPU -> GPU -> AMB and note the number shown in each mode.")
end = time.time() + 60
while time.time() < end:
    os.write(fd, bytes(pkt))
    time.sleep(1)
print("Done.")
