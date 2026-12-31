#!/bin/sh
# Builds the Android app. Needs ANDROID_HOME (SDK platform 35, NDK 27.2.12479018,
# CMake), JDK 17+, Gradle 8.13+, git, python3.
#
#   ./build.sh                       the interpreter runs the game's code
#   ./build.sh --gamedata <folder>   recompile nhc.exe and smackw32.dll from that
#                                    folder to C and build them in (faster; needs
#                                    python3 with capstone). The APK then contains
#                                    game code: keep it to yourself.
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
W=${WORK:-$HERE/build}
UPSTREAM=0c4f72930b7033db56cc180bbd5ee5582db6b79b
SDL=release-2.32.10
mkdir -p "$W"
if [ ! -d "$W/upstream" ]; then
  git init -q "$W/upstream"
  git -C "$W/upstream" fetch -q --depth 1 https://github.com/kingzmanh/the-neverhood-pc $UPSTREAM
  git -C "$W/upstream" -c advice.detachedHead=false checkout -q FETCH_HEAD
fi
[ -d "$W/SDL" ] || git -c advice.detachedHead=false clone -q --depth 1 -b $SDL https://github.com/libsdl-org/SDL "$W/SDL"
rm -rf "$W/upstream/src/gen"
if [ "$1" = --gamedata ]; then
  D=$(cd "$2" && pwd)
  cd "$W/upstream"
  python3 tools/recomp.py "$D/nhc.exe" re/nhc/functions.tsv tools/native_nhc.txt src/gen/nhc nhc
  python3 tools/recomp.py "$D/smackw32.dll@10000000@7f100000" re/smk/functions.tsv tools/native_smk.txt src/gen/smk smk
fi
python3 "$HERE/tools/prepare.py" "$W/upstream" "$W/prepared"
cd "$HERE/android"
gradle --console=plain -q assembleRelease -Pprepared="$W/prepared" -Psdl="$W/SDL"
cp app/build/outputs/apk/release/app-release.apk "$W/neverhood-android.apk"
ls -l "$W/neverhood-android.apk"
