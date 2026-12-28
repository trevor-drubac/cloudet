---
title: Workboard Roadmap
tags: [project, workboard, roadmap]
created: 2026-12-28
status: draft
---

# Workboard Roadmap

Workboard is a tech work log and personal diary for keeping track of the day. This is the order in which it gets built. There are no dates: a milestone is finished when its "Done when" line is true.

**Now:** Milestone 0. No code has been written yet.

| Milestone | Result |
| --------- | ------ |
| 0. Foundations | An empty app window that builds on all three platforms |
| 1. Today (v0.1) | A daily page with tasks, work log and diary, with optional diary encryption |
| 2. Looking back (v0.2) | Calendar, search, tags and a task board |
| 3. Public release (v1.0) | Installers and a stable file format |

## Milestone 0: Foundations

- [ ] Settle the tech stack and encryption method under "Open decisions"
- [ ] Create a separate `workboard` code repository with a license
- [ ] Set up the app
- [ ] Write down the file format for a day, plain and encrypted
- [ ] Run linting, tests and builds automatically on Windows, macOS and Linux

**Done when:** a fresh clone builds and opens a window on all three platforms.

## Milestone 1: Today (v0.1)

- [ ] Choose a journal folder and reopen it on the next launch
- [ ] Open on today's page, created automatically
- [ ] Add, tick off and delete tasks
- [ ] Add timestamped work log entries, including code blocks
- [ ] Write a diary entry, saved in its own file
- [ ] Optional diary encryption: turn on or off, unlock with a password, lock when idle
- [ ] Recovery key, created when encryption is turned on
- [ ] Never write decrypted diary text to disk, including temporary files and logs
- [ ] Go to the previous or next day
- [ ] Save automatically, with safe file writes so nothing is lost
- [ ] Test saving and loading, including hand-edited files, wrong passwords and interrupted encryption

**Done when:** you have used it every day for two weeks without losing an entry.

## Milestone 2: Looking back (v0.2)

- [ ] Calendar showing which days have entries
- [ ] Search across all days (diary entries only while unlocked)
- [ ] Tags for projects, with a page listing every entry for a tag
- [ ] Move unfinished tasks to the next day
- [ ] Task board: open tasks from all days as To do, Doing and Done
- [ ] Global shortcut to log an entry while in another app
- [ ] Light and dark themes

**Done when:** you can answer "when did I last work on this, and what did I do?" in a few seconds.

## Milestone 3: Public release (v1.0)

- [ ] Freeze the file format, and migrate older journals automatically
- [ ] Installers for Windows, macOS and Linux
- [ ] Accessibility check: screen readers, keyboard focus and contrast
- [ ] User guide, plus `CONTRIBUTING.md`, `CODE_OF_CONDUCT.md` and `SECURITY.md`

**Done when:** someone new can install Workboard and write their first day without help.

## Later

- Weekly summary of the work log
- Images and attachments
- Mood or energy tracking
- Reminder to write at the end of the day
- Pull in Git commits as work log entries

## Decided

- **Diary encryption is optional** (2026-12-28). Off by default, diary only, and included from v0.1.

## Open decisions

| Question | Working assumption | Decide by |
| -------- | ------------------ | --------- |
| Encryption method | The open `age` format through an existing, maintained library, never home-made cryptography | Before the file format is written |
| Tech stack | Tauri, React and TypeScript | Start of Milestone 0 |
| License | MIT | Before the code repository is public |
| Name | "Workboard" as a working title | v1.0 |
