---
title: Pi Zero 2 W Kernel
tags: [project, linux, raspberry-pi]
created: 2026-12-31
status: active
---

# Pi Zero 2 W Kernel

**A small custom Linux for the Raspberry Pi Zero 2 W: a trimmed 64-bit kernel, a BusyBox shell, and a script that builds an SD card image.**

## Goal

A kernel that boots on the real board and contains only what the board needs, with every choice readable in one config file.

## How it fits together

Think of starting the board as opening a restaurant:

| Part | Role | File |
| ---- | ---- | ---- |
| Firmware | The landlord: unlocks the building and turns on the power | downloaded by `build.sh`, set up by [`boot/config.txt`](boot/config.txt) |
| Device tree | The floor plan: tells the kernel what hardware is where | built from the kernel source |
| Kernel | The manager: runs the CPU, memory and devices | trimmed by [`kernel.config`](kernel.config) |
| Initramfs | The first staff on shift: a tiny filesystem in memory with a shell | [`rootfs/`](rootfs/) |

## Build

On Ubuntu or Debian, without root for the build itself:

```bash
sudo apt install gcc-aarch64-linux-gnu make flex bison bc libssl-dev libelf-dev mtools dosfstools fdisk curl
```

```bash
./build.sh
```

The result is `build/sdcard.img` (64 MB). All downloads are pinned and checked by checksum. To test it in an emulator first:

```bash
sudo apt install qemu-system-arm
```

```bash
./test-qemu.py
```

## Put it on the board

1. Write `build/sdcard.img` to a microSD card with Raspberry Pi Imager ("Use custom", no customisation). **This erases the card.**
2. Connect a screen to the mini HDMI port and a keyboard to the USB data port (the one nearer the HDMI port, through an OTG adapter), or use a **3.3 V** USB serial adapter at 115200 baud:

   | Adapter | Pi header |
   | ------- | --------- |
   | GND | pin 6 (GND) |
   | RX | pin 8 (GPIO14, TX) |
   | TX | pin 10 (GPIO15, RX) |

   Never connect a 5 V serial adapter or its 5 V wire: the pins are not 5 V tolerant.
3. Insert the card and power the board. A `#` prompt should appear.

There is no password: anyone with a keyboard or serial cable gets a root shell. The system runs from memory, so files you create are lost at power off. The card is mounted read-only at `/boot`.

## Change the kernel

Edit [`kernel.config`](kernel.config) and run `./build.sh` again. Only changed parts are rebuilt. The script stops if Kconfig rejects an option, which usually means that a dependency is missing.

## Status

- [x] Builds (Linux 6.18.71, about 7.7 MB uncompressed)
- [x] Boots in QEMU: four cores, SD card, USB keyboard, HDMI framebuffer, GPIO, watchdog, reboot
- [ ] Boots on a real board
- [ ] Wi-Fi and Bluetooth
- [ ] Persistent root filesystem on the card

**Not testable in QEMU:** the firmware step (`config.txt`), CPU frequency scaling, and I2C, SPI and PWM with real devices. QEMU does not answer the firmware's clock list request, so `Cannot get clock for CPU0` in its log is expected. On the real board it would be a fault.

## Decisions

| Date | Decision | Why |
| ---- | -------- | --- |
| 2026-12-31 | Raspberry Pi kernel tree, not mainline | It has the board's own USB, SD and framebuffer drivers |
| 2026-12-31 | Start from `allnoconfig` and add | Small, quick to build, and every option is there for a reason |
| 2026-12-31 | All drivers built in, no modules | Nothing to install or load on the card |
| 2026-12-31 | Wi-Fi left for later | It also needs firmware files and `wpa_supplicant` |

## Links

- [Raspberry Pi kernel source](https://github.com/raspberrypi/linux)
- [Raspberry Pi firmware](https://github.com/raspberrypi/firmware)
- [config.txt documentation](https://www.raspberrypi.com/documentation/computers/config_txt.html)
