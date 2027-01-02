---
title: Neverhood Android
tags: [project, android, game, porting, sdl, emulation]
created: 2026-12-31
status: active
---

# Neverhood Android

**An Android port of [the-neverhood-pc](https://github.com/kingzmanh/the-neverhood-pc), the native PC runtime for the 1996 game The Neverhood.** You need your own copy of the game (the English Windows CD).

## How it works

Think of the game as an actor who only knows the Windows 95 stage. Upstream rebuilt that stage on modern Windows; this project sets the same stage on a phone, and the actor does not notice.

| Part | What it does |
| ---- | ------------ |
| Upstream `src/rt` | The rebuilt stage: DirectDraw, DirectSound, registry, files. Fetched at build time, not stored here |
| [`tools/prepare.py`](tools/prepare.py) | Copies those sources into the build folder and adapts them (arm64 floating point, interpreter hook) |
| [`native/shim.c`](native/shim.c) | The Windows calls that upstream itself makes, on POSIX and SDL2: files, window, touch, keyboard |
| [`native/present_sdl.c`](native/present_sdl.c) | Draws the 640 x 480 picture with SDL (OpenGL ES), sharp pixels, 4:3 |
| [`native/interp.c`](native/interp.c) | Runs the game's x86 code directly from the player's `nhc.exe` and `smackw32.dll` |
| [`android/`](android/) | The app: disc import screen, game screen with Esc and Keyboard buttons |

Upstream turns the game's machine code into C when it is *built*, which needs the game's files and puts game code in the result. The interpreter does it live instead, like a simultaneous interpreter rather than a printed translation: the app contains nothing from the game. The printed translation is still available with `--gamedata`.

## Install and play

1. Copy your disc image (`.iso` or `.bin`), a `.zip` of the CD, or a folder with the CD's `DATA` and `SETUP` folders to the phone.
2. Install [the APK](https://github.com/trevor-drubac/cloudet/raw/claude/amazing-goodall-hmzgxy/10-projects/neverhood-android/download/neverhood-original.apk) (no game files inside; allow installs from unknown sources) and open **Neverhood player**.
3. Choose the image or folder. It is copied into the app once, about 650 MB.

- Tap to click. **Esc** (or Back) skips a movie and opens the options menu.
- **Keyboard** shows the keyboard, for naming saved games.
- Saves are in `Android/data/io.github.cloudet.neverhood/files/neverhood_registry.txt`, the log in `neverhood.log` next to it. Uninstalling deletes both.
- Needs a 64-bit phone with Android 7 or newer.

## Build

On Linux with JDK 17+, Gradle 8.13+ and `ANDROID_HOME` holding platform 35, NDK 27.2.12479018 and CMake 3.22.1:

```bash
./build.sh
```

```bash
./build.sh --gamedata /path/with/nhc.exe/and/smackw32.dll
```

The second form builds the recompiled game code in, which uses less battery. That APK contains game code: do not share it.

**Signing:** builds use the debug key of the computer they are made on. An APK from another computer cannot update an installed one; uninstall first, which deletes saves.

## Tests

| Command | Checks |
| ------- | ------ |
| `tests/cpu_test.sh <prepared> <work folder> 25000 1` | The interpreter against QEMU's CPU, random instructions, x86-64 and arm64 |
| `tests/make_testgame.sh <folder>` then `tests/run_testgame.sh <main> <folder>` | A small Windows program, standing in for the game, on the Linux build of the runtime |

## Status

- [x] Interpreter, Windows layer, app and build
- [x] Whole app tested in an Android 7 emulator with a stand-in program (import, picture, touch, keyboard, resume, quit)
- [x] Tried with the real game (USA CD image in a ZIP) in an Android 14 emulator: import, intro, first two rooms, save, update, load, 24 frames per second
- [ ] Try it on a real phone

Known limits: the floating-point unit works in 53-bit precision (what Windows sets) and applies rounding modes only when converting to integers.

## Decisions

| Date | Decision | Why |
| ---- | -------- | --- |
| 2026-12-31 | Interpret the game's code instead of building it in | The game files were not available at build time, and the APK stays free of game code |
| 2026-12-31 | Fetch upstream at a fixed commit, adapt by script | Upstream has no licence, so its files are not republished in this public repo |
| 2026-12-31 | 64-bit only | The runtime reserves the game's whole 4 GB address space |

## Links

- Upstream: <https://github.com/kingzmanh/the-neverhood-pc>
- [ScummVM](https://www.scummvm.org/) also plays The Neverhood and has an Android app
