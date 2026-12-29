---
title: Workboard Roadmap
tags: [project, workboard, roadmap]
created: 2026-12-28
status: draft
---

# Workboard Roadmap

Workboard is a light, local desktop app for keeping track of the day on a visual board. This is the order in which it gets built. There are no dates: a milestone is finished when its "Done when" line is true.

**Now:** Milestone 0. No code has been written yet.

| Milestone | Result |
| --------- | ------ |
| 0. Prototype | A clickable board to try out, and proof that the app stays light |
| 1. Today's board (v0.1) | Daily and project boards, saved locally, with full history |
| 2. Sync and privacy (v0.2) | Network share sync and optional diary encryption |
| 3. Looking back (v0.3) | Calendar, search and tags |
| 4. Public release (v1.0) | Installers and a stable file format |

## Resource targets

Goals to measure on every release, not results. "Large board" means 500 cards.

| Measure | Target |
| ------- | ------ |
| Memory with a normal day open | Under 150 MB, including the system web view |
| Processor use when idle | About 0% |
| Start to a usable board | Under 2 seconds |
| Moving cards on a large board | Smooth, with no visible lag |
| After closing the window | Nothing left running |

## Milestone 0: Prototype

- [ ] Clickable prototype of today's board, to agree on how it should feel
- [ ] Bare app window, measured against the resource targets
- [ ] Change the tech stack now if the memory target is out of reach
- [ ] Write down the file format, with history, sync and encryption in mind
- [ ] Create a separate `workboard` code repository with a license

**Done when:** the prototype feels right and the bare app is well inside the targets.

## Milestone 1: Today's board (v0.1)

- [ ] Open on today's board, created automatically with work log, tasks and diary
- [ ] Note, to-do, image and link cards
- [ ] Drag, resize and group cards in columns
- [ ] Project boards, and boards inside boards
- [ ] Undo and redo
- [ ] Version history: preview and restore any card or board, including deleted ones
- [ ] Save automatically, with safe file writes so nothing is lost
- [ ] Zoom with the mouse wheel, and an overview map
- [ ] Delete boards, and restore them from a "Recently deleted" list
- [ ] Export a whole board or part of it as PDF, Markdown, PNG or JPG
- [ ] Test saving, restoring and hand-edited files

**Done when:** you have used it every day for two weeks, lost nothing, and restored an old version successfully.

## Milestone 2: Sync and privacy (v0.2)

- [ ] Choose a network folder and sync in both directions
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
- [ ] Arrows between cards, file cards and code highlighting
- [ ] Light and dark themes

**Done when:** you can answer "when did I last work on this, and what did I do?" in a few seconds.

## Milestone 4: Public release (v1.0)

- [ ] Freeze the file format, and migrate older workspaces automatically
- [ ] Installers for Windows, macOS and Linux
- [ ] Accessibility check: screen readers, keyboard focus and contrast
- [ ] User guide, plus `CONTRIBUTING.md`, `CODE_OF_CONDUCT.md` and `SECURITY.md`

**Done when:** someone new can install Workboard and fill in their first day without help.

## Later

- Weekly summary of the work log
- Drawing on boards
- Board templates
- Pull in Git commits as work log entries

## Decided

- **Light, simple and fully local** (2026-12-29). A feature that breaks the resource targets doesn't ship.
- **Visual boards** (2026-12-29). Cards are placed freely, and each day has its own board.
- **Any change can be reverted** (2026-12-29). History is part of v0.1.
- **Boards can be exported** (2026-12-29). Whole or in part, as PDF, Markdown, PNG or JPG, created locally.
- **Sync goes to a network share** (2026-12-29). Optional, with no server or cloud. The local copy is always the one you work on.
- **Diary encryption is optional** (2026-12-28). Off by default, diary only.

## Open decisions

| Question | Working assumption | Decide by |
| -------- | ------------------ | --------- |
| Tech stack | Tauri, Svelte and TypeScript, if it meets the memory target | End of Milestone 0 |
| Encryption method | The open `age` format through an existing, maintained library, never home-made cryptography | Before the file format is written |
| History clean-up | Keep everything until the user cleans up | End of Milestone 1 |
| License | MIT | Before the code repository is public |
| Name | "Workboard" as a working title | v1.0 |
