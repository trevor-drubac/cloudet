#!/usr/bin/env bash
# Builds build/sdcard.img for the Raspberry Pi Zero 2 W. Needs no root.
# Ubuntu/Debian packages: gcc-aarch64-linux-gnu make flex bison bc libssl-dev
#   libelf-dev mtools dosfstools fdisk curl
set -euo pipefail
cd "$(dirname "$0")"
HERE=$PWD
B=${BUILD_DIR:-$HERE/build}
JOBS=${JOBS:-$(nproc)}
export ARCH=arm64 CROSS_COMPILE=aarch64-linux-gnu-

LINUX=664804e82bca22c2e318d8b626e5d2b235e73466   # raspberrypi/linux rpi-6.18.y (6.18.71)
BUSYBOX=1_36_1
FIRMWARE=1.20260915
FW_URL=https://raw.githubusercontent.com/raspberrypi/firmware/$FIRMWARE/boot

mkdir -p "$B/dl" "$B/fw"
fetch() { # url file sha256
  [ -f "$2" ] || { curl -fsSL -o "$2.part" "$1" && mv "$2.part" "$2"; }
  echo "$3  $2" | sha256sum -c --quiet
}
unpack() { # tarball dir
  [ -d "$2" ] || { mkdir -p "$2.part" && tar xzf "$1" -C "$2.part" --strip-components=1 && mv "$2.part" "$2"; }
}

echo "== Download"
fetch https://codeload.github.com/raspberrypi/linux/tar.gz/$LINUX "$B/dl/linux.tar.gz" 8324a480894c4c12c56c1af0fe0c717984e358c18921838ebbffc1a9b5e66dac
fetch https://codeload.github.com/mirror/busybox/tar.gz/refs/tags/$BUSYBOX "$B/dl/busybox.tar.gz" ea5494846c51d946e5e801d1c099b438f683af8147e0be24ca4001073143110f
fetch $FW_URL/bootcode.bin "$B/fw/bootcode.bin" 4245ec23b58158dc3e55f3e065eb4ecc0c0705d76c8db506e9f824941feee32e
fetch $FW_URL/start.elf "$B/fw/start.elf" 32f990801e7765bae6fe5cb940ba5eeff02dd0dac8dc5474db5b3fd345281790
fetch $FW_URL/fixup.dat "$B/fw/fixup.dat" 7853f2b51e4489f8b3ce6f9c52fd0afdda38c7383961524e0883d34afcb4827b
fetch $FW_URL/LICENCE.broadcom "$B/fw/LICENCE.broadcom" c7283ff51f863d93a275c66e3b4cb08021a5dd4d8c1e7acc47d872fbe52d3d6b
unpack "$B/dl/linux.tar.gz" "$B/linux"
unpack "$B/dl/busybox.tar.gz" "$B/busybox"

echo "== Configure kernel"
make -s -C "$B/linux" KCONFIG_ALLCONFIG="$HERE/kernel.config" allnoconfig >"$B/config.log" 2>&1
# Kconfig silently drops options whose dependencies are missing, so check.
missing=$(grep -E '^CONFIG_' "$HERE/kernel.config" | grep -vxFf "$B/linux/.config" || true)
if [ -n "$missing" ]; then printf 'Not accepted by Kconfig:\n%s\n' "$missing" >&2; exit 1; fi

build_busybox() {
  local d=$B/busybox
  if [ ! -f "$d/.config" ]; then
    make -s -C "$d" defconfig >/dev/null
    # tc does not compile against current kernel headers and isn't needed here.
    sed -i -e 's/^# CONFIG_STATIC is not set/CONFIG_STATIC=y/' -e 's/^CONFIG_TC=y/# CONFIG_TC is not set/' "$d/.config"
    (yes '' || true) | make -s -C "$d" oldconfig >/dev/null
  fi
  make -s -C "$d" -j"$JOBS" busybox busybox.links
}

echo "== Compile kernel and BusyBox (logs in $B)"
build_busybox >"$B/busybox.log" 2>&1 & bb=$!
make -s -C "$B/linux" -j"$JOBS" Image broadcom/bcm2710-rpi-zero-2-w.dtb >"$B/kernel.log" 2>&1 || { tail -30 "$B/kernel.log"; exit 1; }
wait $bb || { tail -30 "$B/busybox.log"; exit 1; }

echo "== Root filesystem"
{
  for d in bin dev etc proc sys tmp root boot; do echo "dir /$d 0755 0 0"; done
  echo "nod /dev/console 0600 0 0 c 5 1"
  echo "file /bin/busybox $B/busybox/busybox 0755 0 0"
  echo "file /etc/inittab $HERE/rootfs/inittab 0644 0 0"
  echo "file /etc/rcS $HERE/rootfs/rcS 0755 0 0"
  echo "slink /init /bin/busybox 0777 0 0"
  # One symlink per applet, all in /bin.
  sed -nE 's/^.*\/([^/]+)$/\1/p' "$B/busybox/busybox.links" | sort -u | grep -vx busybox |
    while read -r a; do echo "slink /bin/$a busybox 0777 0 0"; done
} >"$B/initramfs.list"
"$B/linux/usr/gen_init_cpio" "$B/initramfs.list" | gzip -9n >"$B/initramfs.cpio.gz"

echo "== SD card image"
IMG=$B/sdcard.img
rm -f "$IMG"
truncate -s 64M "$IMG"
echo 'start=2048, type=c, bootable' | sfdisk -q "$IMG"
mformat -i "$IMG@@1M" -F -v ZERO2W -T $((64 * 2048 - 2048)) ::
mcopy -i "$IMG@@1M" "$B"/fw/* "$B/linux/arch/arm64/boot/Image" \
  "$B/linux/arch/arm64/boot/dts/broadcom/bcm2710-rpi-zero-2-w.dtb" \
  "$B/initramfs.cpio.gz" boot/config.txt boot/cmdline.txt ::
mdir -i "$IMG@@1M" ::
echo "Done: $IMG"
