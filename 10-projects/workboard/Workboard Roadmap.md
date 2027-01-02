---
title: Workboard Roadmap
tags: [project, workboard, roadmap]
created: 2026-12-28
status: draft
---

# Workboard Roadmap

Workboard is a light, local app for Windows, Linux and Android, for keeping track of the day on a visual board. This is the order in which it gets built. There are no dates: a milestone is finished when its "Done when" line is true.

**Now:** Milestone 0. The clickable prototype and a bare Windows test app exist, and the memory test on Windows passed (see [[Development Environment]]). Linux and Android are next.

| Milestone | Result |
| --------- | ------ |
| 0. Prototype | A clickable board to try out, and proof that the app stays light |
| 1. Today's board (v0.1) | Daily and project boards, saved locally, with full history |
| 2. Sync and privacy (v0.2) | Network share sync and optional diary encryption |
| 3. Looking back (v0.3) | Calendar, search and tags |
| 4. Android (v0.4) | The same boards on a phone or tablet |
| 5. Public release (v1.0) | Installers and a stable file format |

## Resource targets

Goals to measure on every release, not results. They are for Windows and Linux; Android targets follow after the first test on a real device. "Large board" means 500 cards.

| Measure | Target |
| ------- | ------ |
| Memory with a normal day open | Under 150 MB, including the system web view |
| Processor use when idle | About 0% |
| Start to a usable board | Under 2 seconds |
| Moving cards on a large board | Smooth, with no visible lag |
| After closing the window | Nothing left running |

## Milestone 0: Prototype

- [ ] Clickable prototype of today's board, to agree on how it should feel
- [x] Bare app window on Windows, measured against the resource targets
- [ ] The same bare app on Linux and on a real Android device
- [ ] Try the board with touch: drag, pinch to zoom, and typing on a small screen
- [ ] If the memory target is out of reach or Android doesn't work well, build the same small board with all-Rust screens (Slint first) and compare memory, typing and touch before choosing
- [ ] Write down the file format, with history, sync, encryption and Android in mind
- [ ] Create a separate `workboard` code repository with a license

**Done when:** the prototype feels right and the bare app is well inside the targets and opens on all three platforms.

## Milestone 1: Today's board (v0.1)

- [ ] Open on today's board, created automatically with work log, tasks and diary
- [ ] Note, to-do, image and link cards
- [ ] Drag cards, resize them from any edge or corner, and group them in columns
- [ ] Timer and stopwatch cards that keep counting while the app is closed
- [ ] Appointment cards with a reminder, a month calendar over all boards, and saving to the calendar app on Windows, Linux and Android
- [ ] Choose the text size of each card
- [ ] Connect any two cards with a line: an automatic curve or a path drawn by hand and smoothed, with an optional label, arrows and a choice of thickness
- [ ] Mind maps that arrange themselves, built from the keyboard
- [ ] Project boards, and boards inside boards, shown as a tree in the side menu: add a sub-board, or move a board under another
- [ ] Undo and redo
- [ ] Version history: preview and restore any card or board, including deleted ones
- [ ] Save automatically, with safe file writes so nothing is lost
- [ ] Zoom with the mouse wheel, and an overview map
- [ ] Rename, close and delete boards from the side menu, and restore deleted ones from a "Recently deleted" list
- [ ] Export a whole board or part of it as PDF, Markdown, PNG or JPG
- [ ] Test saving, restoring and hand-edited files on Windows and Linux

**Done when:** you have used it every day for two weeks, lost nothing, and restored an old version successfully.

## Milestone 2: Sync and privacy (v0.2)

- [ ] Choose a network folder and sync in both directions
- [ ] Keep the sync code separate from how the share is reached, so Android can use it too
- [ ] Keep working when the share is offline, then catch up
- [ ] Keep both versions when two computers changed the same card
- [ ] Choose whether the diary is synced
- [ ] Optional diary encryption with a password, idle lock and recovery key, covering diary history too
- [ ] Never write decrypted diary text to disk, including temporary files and logs
- [ ] Test lost connections, two computers at once, wrong passwords and interrupted encryption

**Done when:** two computers share a workspace for two weeks, with the network dropping out, and nothing is lost.

## Milestone 3: Looking back (v0.3)

- [ ] Calendar showing which days have entries
- [ ] Search across all boards and days (diary only while unlocked)
- [ ] Tags for projects
- [ ] Move unfinished tasks to the next day
- [ ] File cards and code highlighting
- [ ] Light and dark themes, or the same as the system

**Done when:** you can answer "when did I last work on this, and what did I do?" in a few seconds.

## Milestone 4: Android (v0.4)

- [ ] Touch controls, and a layout for small screens that still shows the board
- [ ] Keep the workspace in the app's own storage, with export to a folder you pick
- [ ] Connect to the network share from inside the app, with the login stored securely
- [ ] Sync while the app is open, with nothing running in the background
- [ ] Unlock an encrypted diary on the phone
- [ ] Test on at least one phone and one tablet

**Done when:** you can add to today's board on your phone, and it appears on your computer after a sync.

## Milestone 5: Public release (v1.0)

- [ ] Freeze the file format, and migrate older workspaces automatically
- [ ] Installers for Windows and Linux, and an Android package
- [ ] Sign the Windows app and the Android app with their own keys
- [ ] No known problems in third-party packages (`app/check-packages.ps1`), and a fresh look at [[Security]]
- [ ] Accessibility check: screen readers, keyboard focus and contrast
- [ ] User guide, plus `CONTRIBUTING.md`, `CODE_OF_CONDUCT.md` and `SECURITY.md`

**Done when:** someone new can install Workboard and fill in their first day without help.

## Later

- macOS version
- Weekly summary of the work log
- Drawing on boards
- Board templates
- Pull in Git commits as work log entries

## Decided

- **Rust with web screens for now** (2026-12-29). Tauri, with plain HTML, CSS and JavaScript and no Node.js or Svelte. All-Rust screens are the fallback. Files, history and sync stay in separate Rust code, so they can be kept if the screens change.
- **Runs on Windows, Linux and Android** (2026-12-29). Built for computers first, with Android checked early.
- **Light, simple and fully local** (2026-12-29). A feature that breaks the resource targets doesn't ship.
- **Visual boards** (2026-12-29). Cards are placed freely, and each day has its own board.
- **Any change can be reverted** (2026-12-29). History is part of v0.1.
- **Boards can be exported** (2026-12-29). Whole or in part, as PDF, Markdown, PNG or JPG, created locally.
- **Sync goes to a network share** (2026-12-29). Optional, with no server or cloud. The local copy is always the one you work on.
- **Diary encryption is optional** (2026-12-28). Off by default, diary only.

## Open decisions

| Question | Working assumption | Decide by |
| -------- | ------------------ | --------- |
| Keep web screens, or switch to all-Rust | Keep web screens, if they meet the memory target and work on Android | End of Milestone 0 |
| Encryption method | The open `age` format through an existing, maintained library, never home-made cryptography | Before the file format is written |
| Reaching the share from Android | A network share (SMB) client built into the app | Before sync is built |
| History clean-up | Keep everything until the user cleans up | End of Milestone 1 |
| License | MIT | Before the code repository is public |
| Name | "Workboard" as a working title | v1.0 |
