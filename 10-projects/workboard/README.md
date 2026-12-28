# Workboard

**An open-source, local-first desktop workboard for planning and tracking your work.**

Workboard gives you boards, lists and cards on your own machine. It works offline, needs no account, and stores your data in plain files that you own.

> **Status:** early development (pre-alpha). Expect breaking changes. Feedback and contributions are welcome.

<!-- Replace with a real screenshot once the UI exists -->
<!-- ![Workboard screenshot](docs/screenshot.png) -->

---

## Features

- **Boards, lists and cards.** Drag and drop cards between columns, and reorder lists.
- **Local-first.** Everything is saved on your device. No cloud, no login, no telemetry.
- **Plain-file storage.** Each board is a folder of Markdown and JSON, so you can version it with Git, sync it with any file-sync tool, or edit it by hand.
- **Fast and keyboard-friendly.** Open the command palette with `Ctrl/Cmd + K`. Most actions have shortcuts.
- **Card details.** Descriptions in Markdown, checklists, labels, due dates and attachments.
- **Search and filter** across every board.
- **Light and dark themes** that follow your system setting.
- **Cross-platform.** Runs on Windows, macOS and Linux.

### Planned

- [ ] Import from CSV and other board tools
- [ ] Calendar and timeline views
- [ ] Recurring cards and reminders
- [ ] Plugin API
- [ ] Optional peer-to-peer sync between your own devices

See the [roadmap](https://github.com/<your-org>/workboard/issues?q=label%3Aroadmap) for details.

---

## Installation

### Download a release

Pre-built installers will be published on the [Releases](https://github.com/<your-org>/workboard/releases) page:

| Platform | Package |
| -------- | ------- |
| Windows  | `.msi` / `.exe` |
| macOS    | `.dmg` (Apple Silicon and Intel) |
| Linux    | `.AppImage`, `.deb`, `.rpm` |

### Build from source

See [Development](#development) below.

---

## Quick start

1. Launch Workboard.
2. Choose a folder for your workspace. Your boards are saved there.
3. Create a board, add a few lists (for example **To do**, **Doing**, **Done**) and start adding cards.
4. Press `Ctrl/Cmd + K` at any time to search or run a command.

### Keyboard shortcuts

| Action | Shortcut |
| ------ | -------- |
| Command palette | `Ctrl/Cmd + K` |
| New card | `N` |
| New list | `Shift + N` |
| Open selected card | `Enter` |
| Move card left / right | `Ctrl/Cmd + ←` / `→` |
| Search | `/` |
| Toggle theme | `Ctrl/Cmd + Shift + L` |

---

## How your data is stored

A workspace is an ordinary folder:

```
my-workspace/
├── workboard.json          # workspace settings
└── boards/
    └── product-launch/
        ├── board.json      # lists, ordering, labels
        └── cards/
            ├── 0001-write-announcement.md
            └── 0002-update-docs.md
```

Each card is a Markdown file with YAML front matter:

```markdown
---
id: 0001
title: Write announcement
list: doing
labels: [marketing]
due: 2027-01-15
---

Draft the launch post and share it for review.

- [x] Outline
- [ ] First draft
```

Because the format is open, your data stays readable even without Workboard.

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
- Use [Conventional Commits](https://www.conventionalcommits.org/) for commit messages (for example `feat: add card due dates`).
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
