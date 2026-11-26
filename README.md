# Ant Esports Crystal 3 Linux Driver for Ubuntu – CPU & GPU Temperature Display

Linux driver for the **Ant Esports Crystal 3** PC case's temperature display (the digital LCD showing CPU / GPU / AMB). It shows the real **CPU temperature** and **GPU temperature** on **Ubuntu** and other Linux distributions (tested on Ubuntu 26.04 LTS; it should work on any distribution with systemd, such as Debian, Fedora or Arch), and the display's own button switches between **CPU**, **GPU** and **AMB** (ambient), just like the Windows software.

Ant Esports only ships Windows software for the Crystal 3. On Linux the temperature display stays blank or shows `---`, because it expects the computer to keep sending it temperatures. This driver does that, as a small C program run by systemd.

The display connects over USB and identifies as **`HWCX USB Display`**, USB ID **`0145:1001`**. If `lsusb` shows that device, this driver is for you.

> Not affiliated with or endorsed by Ant Esports. Product names are used only to identify compatible hardware.

## Supported hardware

| | |
|---|---|
| Display | USB HID device `HWCX USB Display`, ID `0145:1001` (check with `lsusb`) |
| CPU | Intel (`coretemp`) or AMD (`k10temp`) |
| GPU | NVIDIA, via `nvidia-smi`. Without it, GPU mode shows `0`. |
| OS | **Ubuntu** (tested on 26.04 LTS), or any Linux with systemd and udev |

Other cases with the same `0145:1001` temperature display may also work. Please open an issue to report other models that work.

## Install

### Ubuntu quick start

```bash
sudo apt install build-essential git

git clone https://github.com/shukla-labs/ant-esports-crystal-3-linux-driver.git
cd ant-esports-crystal-3-linux-driver
make
sudo make install
```

On other distributions, install a C compiler, `make` and `git` with your package manager (for example `sudo dnf install gcc make git` on Fedora, or `sudo pacman -S base-devel git` on Arch), then run the same last four commands.

### Installing a specific release

`git clone` gets the latest code. To install a tested release instead, clone its tag:

```bash
git clone --branch v1.0.0 --depth 1 https://github.com/shukla-labs/ant-esports-crystal-3-linux-driver.git
```

If you don't use git, download the source zip from the [Releases](https://github.com/shukla-labs/ant-esports-crystal-3-linux-driver/releases) page, extract it, and run `make` and `sudo make install` inside the folder.

`sudo make install` does the following:

- creates a system user `ant-display` with no login and no home directory
- installs `ant_display` to `/usr/local/bin`
- installs a udev rule so that user can write to the display
- installs `ant-display.service`, then enables and starts it

The display should show the CPU temperature within a couple of seconds. Press its button to switch to GPU or AMB.

To install somewhere else, use for example `sudo make install PREFIX=/usr`.

## Check that it works

```bash
systemctl status ant-display.service      # should be "active (running)"
ant_display -n                            # prints the temperatures it would send
```

The values from `ant_display -n` should match the display.

## Uninstall

```bash
sudo make uninstall
```

This stops the service and removes the binary, the service, the udev rule and the `ant-display` user.

## How it works

The display is a plain USB HID device. Once a second, the driver writes a 64-byte report to its `/dev/hidrawN` node:

| Byte | Value |
|---|---|
| 0 | `0x02` |
| 1 | CPU temperature, °C |
| 2 | GPU temperature, °C |
| 3–63 | `0` |

- The display shows byte 1 in CPU mode and byte 2 in GPU mode.
- AMB mode uses the display's own sensor, so the computer doesn't send it.
- The button is handled entirely by the display and sends nothing back. That's why both temperatures go in every report.
- Non-zero values in bytes 3 and up change the decimal digit shown, so they stay at `0`.
- If no report arrives for about 2 seconds, the display goes blank.

The CPU temperature comes from the `hwmon` sensor labelled `Package id 0` (Intel) or `Tctl`/`Tdie` (AMD). The GPU temperature comes from `nvidia-smi` every 2 seconds, or every 30 seconds while it isn't answering.

### Options

```
ant_display [-d /dev/hidrawN] [-n]
  -d PATH  use this hidraw device instead of auto-detecting it
  -n       dry run: print the temperatures, do not open the display
```

### Tools

`tools/` has the two scripts that were used to work out the protocol. They're useful if your display behaves differently:

- `listen_button.py [/dev/hidrawN]` prints anything the display sends to the computer for 30 seconds. It sends nothing when the button is pressed.
- `probe_layout.py [/dev/hidrawN]` sends `11, 22, 33, …` in bytes 1–8 for 60 seconds, so you can see which byte each mode shows. Stop the service first.

Both need root, or membership of the `ant-display` group.

## Troubleshooting

- **`Display 0145:1001 not found`**: check that `lsusb` lists `0145:1001` and that the display's USB header is connected to the motherboard.
- **`Cannot open /dev/hidrawN: Permission denied`**: the udev rule hasn't been applied yet. Run `sudo udevadm trigger --action=add --subsystem-match=hidraw`, or replug the display or reboot.
- **CPU shows `0`**: your CPU sensor uses a label the driver doesn't know. Look in `/sys/class/hwmon/hwmon*/temp*_label` and open an issue with what you find.
- **GPU shows `0`**: run `nvidia-smi` as a normal user. If that fails, the service can't read the GPU either.
- **Logs**: `journalctl -u ant-display.service`

## FAQ

**Does Ant Esports provide a Linux or Ubuntu driver for the Crystal 3?**
No. The official software is Windows-only. This project is an independent open-source driver.

**Why does the Crystal 3 temperature display show nothing on Linux?**
The display has no temperature sensor for the CPU or GPU. The computer has to keep sending it readings, and without software doing that on Linux it stays blank.

**Does the CPU/GPU/AMB button work?**
Yes. The driver sends both temperatures every second and the display picks the one for the selected mode.

## License

[MIT](LICENSE)
