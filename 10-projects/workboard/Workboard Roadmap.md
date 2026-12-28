---
title: Workboard Roadmap
tags: [project, workboard, roadmap]
created: 2026-12-28
status: draft
---

# Workboard Roadmap

The order in which Workboard gets built. Each milestone ends with something that works, and there are no dates: a milestone is finished when its "Done when" line is true.

**Now:** Milestone 0. No code has been written yet.

| Milestone | Result |
| --------- | ------ |
| 0. Foundations | An empty app window that builds on all three platforms |
| 1. First usable version (v0.1) | Boards, lists and cards, saved as plain files |
| 2. Everyday use (v0.2) | Card details, search, shortcuts and themes |
| 3. Public release (v1.0) | Installers and a stable file format |

## Milestone 0: Foundations

- [ ] Confirm the working assumptions listed under "Open decisions"
- [ ] Create a separate `workboard` code repository with a license
- [ ] Set up the Tauri, React and TypeScript app
- [ ] Write down the file format for workspaces, boards and cards
- [ ] Run linting, tests and builds automatically on Windows, macOS and Linux

**Done when:** a fresh clone builds and opens a window on all three platforms.

## Milestone 1: First usable version (v0.1)

- [ ] Choose a workspace folder and reopen it on the next launch
- [ ] Create, rename and delete boards, lists and cards
- [ ] Drag and drop cards within and between lists
- [ ] Reorder lists
- [ ] Edit a card's title and description
- [ ] Save every change automatically as Markdown and JSON
- [ ] Protect against data loss: safe file writes, and undo for deletes
- [ ] Test saving and loading, including damaged or hand-edited files

**Done when:** Workboard's own tasks are tracked in Workboard, and restarting the app never loses a change.

**Not in v0.1:** search, themes, attachments, the command palette, and sync.

## Milestone 2: Everyday use (v0.2)

- [ ] Checklists, labels and due dates
- [ ] Search and filter across boards
- [ ] Keyboard shortcuts and the command palette
- [ ] Light and dark themes that follow the system
- [ ] Attachments
- [ ] Pick up changes made to files outside the app

**Done when:** a full day's work can be managed without touching the mouse.

## Milestone 3: Public release (v1.0)

- [ ] Freeze the file format, and migrate older workspaces automatically
- [ ] Installers for Windows, macOS and Linux, signed where the platform expects it
- [ ] Accessibility check: screen readers, keyboard focus and contrast
- [ ] Smooth performance on a board with 1,000 cards
- [ ] User guide, plus `CONTRIBUTING.md`, `CODE_OF_CONDUCT.md` and `SECURITY.md`

**Done when:** someone new can install Workboard and create a board without help.

## Later

Ideas for after v1.0, in no particular order:

- Import from CSV and other board tools
- Calendar and timeline views
- Recurring cards and reminders
- Plugin API
- Optional peer-to-peer sync between your own devices

## Open decisions

| Question | Working assumption | Decide by |
| -------- | ------------------ | --------- |
| Name | "Workboard" as a working title | v1.0 |
| Tech stack | Tauri, React and TypeScript | Start of Milestone 0 |
| License | MIT | Before the code repository is public |
| Storage | One folder per board, one Markdown file per card | End of Milestone 0 |
