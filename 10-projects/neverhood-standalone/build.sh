#!/bin/sh
# Builds the app. Needs ANDROID_HOME (platform 37.0, build-tools 36, NDK 23.2.8568313,
# CMake), JDK 17+, Gradle 9.7+ (GRADLE=path if it is not the one on PATH), git, python3.
set -e
HERE=$(cd "$(dirname "$0")" && pwd)
W=${WORK:-$HERE/build}
GRADLE=${GRADLE:-gradle}
NDK=$ANDROID_HOME/ndk/23.2.8568313
ABIS=${ABIS:-arm64-v8a x86_64}
JOBS=${JOBS:-$(nproc)}
SCUMMVM=v2026.4.0
OBOE=1.9.3
mkdir -p "$W"
CMAKE=$(ls -d "$ANDROID_HOME"/cmake/*/bin | tail -1)
clone() { [ -d "$W/$1" ] || git -c advice.detachedHead=false clone -q --depth 1 -b "$3" "$2" "$W/$1"; }
clone oboe https://github.com/google/oboe $OBOE
if [ ! -f "$W/scummvm/.patched" ]; then
  clone scummvm https://github.com/scummvm/scummvm $SCUMMVM
  git -C "$W/scummvm" checkout -q -f
  python3 "$HERE/tools/patch.py" "$W/scummvm"
  touch "$W/scummvm/.patched"
fi
for abi in $ABIS; do
  D=$W/$abi
  mkdir -p "$D"
  if [ ! -f "$D/oboe/liboboe.a" ]; then
    "$CMAKE/cmake" -S "$W/oboe" -B "$D/oboe" -GNinja -DCMAKE_MAKE_PROGRAM="$CMAKE/ninja" \
      -DCMAKE_TOOLCHAIN_FILE="$NDK/build/cmake/android.toolchain.cmake" -DANDROID_ABI=$abi \
      -DANDROID_PLATFORM=21 -DANDROID_STL=c++_static -DCMAKE_BUILD_TYPE=Release > "$D/oboe.log" 2>&1
    "$CMAKE/ninja" -C "$D/oboe" >> "$D/oboe.log"
  fi
  if [ ! -f "$D/config.mk" ]; then
    (cd "$D" && ANDROID_SDK_ROOT=$ANDROID_HOME ANDROID_NDK_ROOT=$NDK CXXFLAGS="-I$W/oboe/include" \
      LDFLAGS="-L$D/oboe -Wl,-z,max-page-size=16384" "$W/scummvm/configure" --host=android-$abi \
      --enable-release --disable-debug --disable-all-engines --enable-engine=neverhood \
      --disable-eventrecorder --disable-tts --disable-cloud --disable-sdlnet --disable-enet > configure.log)
  fi
  make -C "$D" -j"$JOBS" libscummvm.so > "$D/make.log" 2>&1 || { tail -30 "$D/make.log"; exit 1; }
  mkdir -p "$W/app/lib/$abi"
  "$(ls -d "$NDK"/toolchains/llvm/prebuilt/*)/bin/llvm-strip" -o "$W/app/lib/$abi/libscummvm.so" "$D/libscummvm.so"
done
S=$W/scummvm
rm -rf "$W/app/assets"
mkdir -p "$W/app/assets/assets" "$W/app/assets/doc"
cp "$S"/gui/themes/scummremastered.zip "$S"/gui/themes/scummmodern.zip "$S"/gui/themes/gui-icons.dat \
  "$S"/dists/engine-data/neverhood.dat "$S"/dists/engine-data/encoding.dat "$S"/dists/android/gamepad.svg "$W/app/assets/assets/"
cp "$S"/COPYING "$S"/COPYRIGHT "$S"/AUTHORS "$W/app/assets/doc/"
(cd "$W/app/assets" && find assets doc -type f | sort | xargs md5sum > MD5SUMS)
cd "$HERE/android"
"$GRADLE" --console=plain -q assembleRelease -Pscummvm="$S" -Pbuilt="$W/app" --project-cache-dir "$W/gradle-cache"
cp "$W/app/gradle/outputs/apk/release/"*-release.apk "$W/neverhood.apk"
ls -l "$W/neverhood.apk"
