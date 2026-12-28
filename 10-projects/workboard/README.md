# Workboard

**An open-source desktop app for keeping track of your day: a tech work log and a personal diary in one place.**

Open Workboard and you see today. Note what you worked on, write a few lines about your day, and tick off your tasks. Everything stays on your own machine in plain files. It works offline and needs no account.

> **Status:** planning. No code has been written yet, so everything below describes the intended app. Feedback is welcome.

---

## What a day looks like

Each day is one page with three parts:

| Part | What it's for |
| ---- | ------------- |
| **Tasks** | What you plan to do today. Unfinished tasks can move to tomorrow. |
| **Work log** | Timestamped entries on what you did: fixes, decisions, commands, code snippets, links. |
| **Diary** | Free writing about your day, kept separate from work. |

## Features

- **Opens on today.** Start typing straight away, with no setup for each day.
- **Quick log.** Add a timestamped work entry with one shortcut.
- **Made for tech work.** Markdown, code blocks with highlighting, and tags for projects.
- **Look back.** Browse by calendar, or search every past day.
- **Task board.** See open tasks from all days as To do, Doing and Done.
- **Work and diary kept apart.** They are saved in separate files, so you can share or back up your work log without your diary.
- **Private by default.** No cloud, no login, no telemetry.
- **Optional diary encryption.** Lock your diary with a password. Off by default, and your work log stays in plain files either way.

See the [roadmap](Workboard%20Roadmap.md) for the build order.

## How your data is stored

Your journal is an ordinary folder, with one Markdown file per day for each part:

```
my-journal/
├── work/
│   └── 2027/
│       └── 2027-01-15.md     # tasks and work log
└── diary/
    └── 2027/
        └── 2027-01-15.md     # personal entry
```

A work file looks like this:

```markdown
---
date: 2027-01-15
tags: [website, backend]
---

## Tasks

- [x] Fix the login timeout
- [ ] Review the backup script

## Work log

- **09:40** Login timeout came from an expired session token. Added a refresh.
- **14:15** Decided to keep SQLite for now. Simpler to back up.
```

The files are readable in any text editor, including Obsidian, even without Workboard (unless you encrypt the diary).

**Keep your journal folder out of public repositories.** Plain files can be read by anyone who can open the folder.

### Encrypting the diary

Encryption is optional and covers the diary only. When you turn it on:

- Existing and new diary entries are saved as encrypted files, and Workboard asks for your password to open them.
- You get a recovery key to keep somewhere safe. **If you lose both the password and the recovery key, the entries cannot be recovered.**
- Other apps, including Obsidian, can no longer read the diary. You can turn encryption off again to get plain Markdown back.
- File names stay visible, so someone with access to the folder can see which days have an entry, but not what it says.
- Copies made earlier, such as backups or synced versions, stay unencrypted until you delete them.

---

## Development

### Tech stack

- **Shell:** [Tauri](https://tauri.app/) (Rust), which keeps the app small and fast
- **UI:** TypeScript + React
- **Build tooling:** Vite
- **Tests:** Vitest (UI), `cargo test` (Rust core)

### Prerequisites

- [Node.js](https://nodejs.org/) 20 or later
- [Rust](https://www.rust-lang.org/tools/install), stable toolchain
- Platform dependencies for Tauri:
  - **Windows:** Microsoft C++ Build Tools and WebView2 (included with Windows 11)
  - **macOS:** Xcode Command Line Tools
  - **Linux:** `webkit2gtk`, `libappindicator` and build essentials (see the [Tauri prerequisites guide](https://tauri.app/start/prerequisites/))

### Getting started

```bash
git clone https://github.com/<your-org>/workboard.git
cd workboard
npm install
npm run tauri dev
```

### Common scripts

| Command | What it does |
| ------- | ------------ |
| `npm run tauri dev` | Run the app with hot reload |
| `npm run tauri build` | Build release installers for your platform |
| `npm test` | Run the UI tests |
| `cargo test --manifest-path src-tauri/Cargo.toml` | Run the Rust tests |
| `npm run lint` | Lint and type-check |
| `npm run format` | Format the code |

### Project layout

```
workboard/
├── src/            # React UI (components, state, views)
├── src-tauri/      # Rust backend: file storage, OS integration
├── docs/           # User and developer documentation
└── tests/          # End-to-end tests
```

---

## Contributing

Contributions of every size are welcome: bug reports, docs fixes, design feedback and code.

1. Read [CONTRIBUTING.md](CONTRIBUTING.md) and our [Code of Conduct](CODE_OF_CONDUCT.md).
2. Look for issues labelled [`good first issue`](https://github.com/<your-org>/workboard/issues?q=label%3A%22good+first+issue%22) or [`help wanted`](https://github.com/<your-org>/workboard/issues?q=label%3A%22help+wanted%22).
3. Fork the repo, create a branch (`git checkout -b feat/my-change`), and open a pull request.

Please:

- Keep pull requests focused on one change.
- Add or update tests for behaviour you change.
- Use [Conventional Commits](https://www.conventionalcommits.org/) for commit messages (for example `feat: add calendar view`).
- Open an issue to discuss large changes before you start.

### Reporting bugs

Open an [issue](https://github.com/<your-org>/workboard/issues/new) with your OS, Workboard version, the steps to reproduce, and what you expected to happen.

### Security

Please don't report security problems in public issues. See [SECURITY.md](SECURITY.md) for how to report them privately.

---

## License

Workboard is released under the [MIT License](LICENSE).

---

## Acknowledgements

Built with [Tauri](https://tauri.app/), [React](https://react.dev/) and the many open-source libraries listed in `package.json` and `Cargo.toml`.
