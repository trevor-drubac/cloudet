#!/usr/bin/env python3
"""Boot the built image in QEMU (raspi3b, same chip family) and check it.

This exercises the kernel, device tree, serial console, SD card and shell.
It does not run the Raspberry Pi firmware, so config.txt is not tested.
"""
import os, re, selectors, shutil, subprocess, sys, time

here = os.path.dirname(os.path.abspath(__file__))
b = os.environ.get("BUILD_DIR", os.path.join(here, "build"))
boot = os.path.join(b, "linux/arch/arm64/boot")
sd = os.path.join(b, "test-sd.img")
shutil.copyfile(os.path.join(b, "sdcard.img"), sd)
cmdline = open(os.path.join(here, "boot/cmdline.txt")).read().strip()
qemu = subprocess.Popen(
    ["qemu-system-aarch64", "-M", "raspi3b", "-kernel", f"{boot}/Image",
     "-dtb", f"{boot}/dts/broadcom/bcm2710-rpi-zero-2-w.dtb",
     "-initrd", f"{b}/initramfs.cpio.gz", "-append", cmdline,
     "-drive", f"file={sd},if=sd,format=raw", "-device", "usb-kbd",
     "-display", "none", "-serial", "null", "-serial", "stdio",
     "-monitor", "none", "-no-reboot"],
    stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
sel = selectors.DefaultSelector()
sel.register(qemu.stdout, selectors.EVENT_READ)
log = ""

def wait(pattern, timeout):
    global log
    start, end = len(log), time.time() + timeout
    while time.time() < end:
        if sel.select(0.2):
            data = os.read(qemu.stdout.fileno(), 65536)
            if not data:
                break
            log += data.decode(errors="replace").replace("\r", "")
        m = re.search(pattern, log[start:])
        if m:
            return m
    return None

def run(cmd):
    # The quotes keep the echoed command line from matching the end marker.
    qemu.stdin.write(f"{cmd}; echo E''ND\n".encode()); qemu.stdin.flush()
    m = wait(r"(?s)E''ND\n(.*?)END\n", 15)
    return m.group(1).strip() if m else "(no answer)"

results = []
def check(name, ok, detail=""):
    results.append(ok)
    print(f"{'PASS' if ok else 'FAIL'}  {name}  {detail}")

try:
    ok = wait(r"Welcome to .*\n(?s:.*?)# ", 60)
    check("boots to a shell", bool(ok), ok.group(0).splitlines()[0] if ok else "")
    if ok:
        for name, cmd, want in [
            ("4 CPU cores", "nproc", r"^4$"),
            ("SD card mounted", "ls /boot", r"config\.txt"),
            ("GPIO controller", "ls /dev", r"gpiochip0"),
            ("USB keyboard", "for i in 1 2 3 4 5 6 7 8; do grep Name /proc/bus/input/devices && break; sleep 1; done", r"(?i)qemu.*keyboard"),
            ("HDMI framebuffer", "cat /proc/fb", r"BCM2708"),
            ("watchdog", "ls /dev", r"watchdog0"),
            ("no kernel warnings", "dmesg | grep -cE 'Oops|BUG:|WARNING:|Call trace|Kernel panic'", r"^0$"),
        ]:
            out = run(cmd)
            check(name, bool(re.search(want, out, re.M)))
        qemu.stdin.write(b"reboot\n"); qemu.stdin.flush()
        wait(r"(?!)", 20)  # never matches: returns when QEMU exits
        check("clean reboot", qemu.poll() is not None)
finally:
    if qemu.poll() is None:
        qemu.kill()
    qemu.wait()
    os.remove(sd)
    open(os.path.join(b, "qemu.log"), "w").write(log)
sys.exit(0 if all(results) else 1)
