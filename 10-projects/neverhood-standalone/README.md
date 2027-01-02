---
title: Neverhood Standalone
tags: [project, android, game, scummvm]
created: 2027-01-01
status: active
---

# Neverhood Standalone

**An Android app that is just The Neverhood: open it and the game starts.** You need your own copy of the game's data files. ScummVM does not have to be installed.

It is the Neverhood engine of [ScummVM](https://www.scummvm.org/) 2026.4.0, compiled for the phone's processor and cut down to this one game. The sibling project [Neverhood Android](../neverhood-android/README.md) runs the original 1996 program instead, which needs `nhc.exe` from the CD.

## Install and play

1. Copy the folder with the seven `.blb` files (`a c hd i m s t`) to the phone. A `.zip`, `.iso` or `.bin` with them works too.
2. Install [the APK](https://github.com/trevor-drubac/cloudet/raw/claude/amazing-goodall-hmzgxy/10-projects/neverhood-standalone/download/neverhood.apk) (no game files inside; allow installs from unknown sources) and open **The Neverhood**.
3. Choose the folder. It is copied into the app once, about 640 MB; the copy on the phone can then be deleted.

- Tap to click. One tap during the logos or the intro movie goes straight to the first room.
- **Back** is Esc: opens the game's own menu.
- The three lines at the top right open the menu with save, load and options. Autosave runs every five minutes.
- The mouse icon below it switches between tapping directly and using the screen as a touchpad.
- Needs a 64-bit phone with Android 7 or newer. Uninstalling deletes the game files and saves.

With USB debugging the files can also be copied straight in, after opening the app once (run this in the folder with the files):

```bash
adb push a.blb c.blb hd.blb i.blb m.blb s.blb t.blb /sdcard/Android/data/io.github.cloudet.neverhoodgame/files/game/
```

### One APK with the game inside

[`tools/pack.sh`](tools/pack.sh) puts your own `.blb` files into the APK, for your own phone. No import, and the game is stored only once. **The result contains the game: never share or upload it.**

```bash
BUILD_TOOLS=$ANDROID_HOME/build-tools/36.0.0 tools/pack.sh download/neverhood.apk /path/to/blb/folder neverhood-full.apk
```

## Build

On Linux with JDK 17+, Gradle 9.7+ and `ANDROID_HOME` holding platform 37.0, build-tools 36, NDK 23.2.8568313 and CMake:

```bash
./build.sh
```

| Part | What it does |
| ---- | ------------ |
| [`build.sh`](build.sh) | Fetches ScummVM and Oboe at fixed versions, compiles the engine, packs the app |
| [`tools/patch.py`](tools/patch.py) | The changes to ScummVM: direct start, tap to click, Back as Esc, autosave, no list of games, no crash on damaged animations |
| [`android/`](android/) | The app around it: one-time import screen, manifest, icon |

Builds are signed with the debug key of the computer they are made on. An APK from another computer cannot update an installed one; uninstall first, which deletes saves.

## Status

Tested in an Android 7 emulator with the [free official demo](https://downloads.scummvm.org/frs/demos/neverhood/): import, intro movie, playing by touch, save, load, leaving and returning, quitting, updating the app.

- [x] Built and tested with the demo
- [x] Tried with the full game (USA CD image in a ZIP) in an Android 14 emulator running the phone (arm64) APK: import, intro, first two rooms, save, autosave, load
- [x] Runs on a real phone (reported by the owner)

## Licence

ScummVM is under the GNU GPL version 3 or later, and so is this app, including the files in this folder. Anyone who gets the APK may also have its source: this folder plus ScummVM at the tag in `build.sh`. The game's own files are not covered and must not be shared or committed.
