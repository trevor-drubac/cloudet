# Workboard

**A light, open-source app for Windows, Linux and Android, for keeping track of your day on a visual board: tech work log, tasks and personal diary in one place.**

Open Workboard and you see today's board. Drop notes, to-do lists, images and links anywhere on it, log what you worked on, and write a few lines about your day. Everything stays on your own devices, and you can go back to any earlier version.

> **Status:** planning. There is a [clickable prototype](prototype/index.html) and a bare [test app](app/) used for measurements, but no usable app yet, so everything below describes the intended app. Feedback is welcome.

---

## Principles

1. **Simple.** A small set of card types that work the same way everywhere.
2. **Light.** Little memory, almost no processor use when idle, and nothing left running after you close it.
3. **Local.** No cloud, account or telemetry. It works fully offline.
4. **Reversible.** Every change can be undone, today or months later.

## Features

- **A board for each day.** Workboard opens on today, with a work log, tasks and diary ready to fill in.
- **Boards for anything else.** Create boards for projects or ideas, and place boards inside boards. The side menu shows them as a tree, like folders.
- **Free layout.** Drag cards anywhere, group them in columns, and connect any two with a line or arrow, drawn by hand if you like.
- **Simple cards.** Notes, to-do lists, images, links, files and code snippets.
- **Mind maps.** Start with a central idea and add branches from the keyboard. The map arranges itself.
- **Timer and stopwatch.** Place them on any board. They keep counting while Workboard is closed; a finished timer shows a notice and plays a sound while it is open.
- **Calendar.** Add appointments with a reminder, see them by month, and save them to the calendar app on your computer or phone. Workboard itself reminds you while it is open.
- **Version history.** Restore a card or a whole board to an earlier version.
- **Sync to a network share.** Optionally keep a copy on a NAS or shared folder, and use it from more than one computer or phone.
- **Export.** Save a whole board or part of it as PDF, Markdown, PNG or JPG, with or without the diary.
- **Optional diary encryption.** Lock your diary with a password. Off by default, and work stays in plain files either way.

See the [roadmap](Workboard%20Roadmap.md) for the build order.

## Undo and version history

- `Ctrl/Cmd + Z` undoes recent changes while you work.
- Workboard also saves earlier versions as you go. Open **History** on a card or board to preview and restore one.
- Restoring adds a new version, so a restore can be undone too.
- Deleted cards and boards can be restored from history.
- History is kept until you choose to clean it up. It takes extra disk space, mostly for images.

History protects you from mistakes, not from a failed disk. Keep a backup as well, for example through sync.

## Sync to a network share

You always work on the local copy, so Workboard stays fast and keeps working when the share is offline. When the share is available, changes are copied in both directions.

- **No server needed.** Any folder your computer can open works, such as `\\nas\workboard`.
- **On Android,** the app has to connect to the share itself, so you enter its address and login once. It syncs while the app is open.
- **No silent overwrites.** If the same card was changed on two computers, both versions are kept and you choose.
- **History comes along,** so a deletion that syncs by mistake can still be restored.
- **Your choice of what to sync.** You can leave the diary out. An encrypted diary stays encrypted on the share.

Anyone with access to the share can read what isn't encrypted.

## How your data is stored

A workspace is an ordinary folder. On Android it sits in the app's own storage, which other apps can't open, so you export or sync to get at the files. Text is Markdown, and layout is kept separately in JSON:

```
my-workspace/
├── days/
│   └── 2027-01-15/
│       ├── board.json        # where each card sits
│       ├── work-log.md
│       └── tasks.md
├── diary/
│   └── 2027-01-15.md         # separate, can be encrypted
├── boards/
│   └── home-server/
│       ├── board.json
│       └── cards/
│           └── backup-plan.md
├── files/                    # images and attachments
└── .history/                 # earlier versions
```

You can read the text in any editor, including Obsidian, even without Workboard (unless you encrypt the diary).

**Keep your workspace out of public repositories.** Plain files can be read by anyone who can open the folder.

### Encrypting the diary

Encryption is optional and covers the diary only. When you turn it on:

- Existing and new diary entries, including their history, are saved as encrypted files. Workboard asks for your password to open them.
- You get a recovery key to keep somewhere safe. **If you lose both the password and the recovery key, the entries cannot be recovered.**
- Other apps, including Obsidian, can no longer read the diary. You can turn encryption off again to get plain Markdown back.
- File names stay visible, so someone with access to the folder can see which days have an entry, but not what it says.
- Copies made elsewhere earlier, such as backups, stay unencrypted until you delete them.

---

## Development

### Tech stack

This is the choice for now. The Windows [test app](Development%20Environment.md) is within the memory target. If later versions use too much memory or the app works poorly on Android, the fallback is to write the screens in Rust too (see the [roadmap](Workboard%20Roadmap.md)).

- **Shell:** [Tauri](https://tauri.app/) 2 (Rust), for Windows, Linux and Android
- **UI:** plain HTML, CSS and JavaScript, with no Node.js or build step
- **Tests:** `cargo test` for the Rust core; UI testing is still to be chosen

### Prerequisites

Only needed to build Workboard, not to use it. See the [Tauri prerequisites guide](https://tauri.app/start/prerequisites/) for details.

- **All platforms:** [Rust](https://www.rust-lang.org/tools/install), stable toolchain
- **Windows:** Microsoft C++ Build Tools and WebView2 (included with Windows 11)
- **Linux:** WebKitGTK and build essentials
- **Android:** Java 17, the Android SDK and the NDK (see [how it is set up](Development%20Environment.md))

See [Development Environment](Development%20Environment.md) for exact versions, setup and build commands.

See [Security](Security.md) for what protects your boards, and what does not yet.

### Project layout

```
workboard/
├── ui/             # HTML, CSS and JavaScript
├── src-tauri/      # Rust core: files, history, sync
└── docs/           # User and developer documentation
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

Built with [Tauri](https://tauri.app/) and the open-source libraries listed in `Cargo.toml`.
