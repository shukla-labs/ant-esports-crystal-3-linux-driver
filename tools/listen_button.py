#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Prints every input report the Ant Esports display sends for 30 seconds.
# Press the CPU/GPU/AMB button a few times while it runs.
import os, select, sys, time

dev = sys.argv[1] if len(sys.argv) > 1 else "/dev/hidraw0"
fd = os.open(dev, os.O_RDONLY | os.O_NONBLOCK)
print(f"Listening on {dev} for 30s - press the button now...", flush=True)
end = time.time() + 30
n = 0
while time.time() < end:
    r, _, _ = select.select([fd], [], [], 0.5)
    if r:
        data = os.read(fd, 64)
        n += 1
        print(f"{time.strftime('%H:%M:%S')}  {data[:16].hex(' ')}", flush=True)
print(f"Done. {n} reports received.")
