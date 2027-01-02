#!/bin/sh
# Makes one APK with the game inside, for your own phone: pack.sh <app.apk> <folder with the .blb files> <out.apk>
# Needs JDK 17+ and BUILD_TOOLS=<Android SDK>/build-tools/<version>. Signs with the Android debug
# key (KEYSTORE), so it can update the app it was made from. It contains the game: never share it.
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
java "$HERE/Pack.java" "$1" "$2" "$3.tmp"
"$BUILD_TOOLS/zipalign" -f -P 16 4 "$3.tmp" "$3"
rm "$3.tmp"
java -jar "$BUILD_TOOLS/lib/apksigner.jar" sign --v4-signing-enabled false --ks "${KEYSTORE:-$HOME/.android/debug.keystore}" --ks-pass pass:android "$3"
java -jar "$BUILD_TOOLS/lib/apksigner.jar" verify "$3"
ls -l "$3"
