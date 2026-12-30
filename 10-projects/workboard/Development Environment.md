---
title: Development Environment
aliases: [Dev setup, Build environment, Tauri setup, Rust setup]
tags: [project, workboard, environment, configuration, setup, windows, rust, cargo, tauri, webview2, cpp-build-tools, performance]
created: 2026-12-29
status: active
---

# Development Environment

> [!abstract] What this note is
> What is installed to build Workboard on Windows, how it is configured, how to build and measure the app, and how to remove it all again. The plan is in [[Workboard Roadmap]].

## Installed on Windows
#environment #windows

| Tool | Version | Installed with | Purpose |
| ---- | ------- | -------------- | ------- |
| Visual Studio Build Tools 2022 | 17.14.47 | winget | Linker and libraries that Rust needs on Windows |
| C++ x64/x86 tools (MSVC) | 14.44.35207 | part of Build Tools | Linker |
| Windows 11 SDK | 10.0.26100 | part of Build Tools | Windows system libraries |
| rustup | 1.29.3 | winget | Installs and updates Rust |
| Rust and Cargo | 1.101.0, stable | rustup | Compiler and package manager |
| Tauri command-line tool | 2.13.1 | cargo | Icons, development mode, later Android |
| WebView2 | 159.0.4402.78 | included with Windows 11 | Shows the app's screens |

Node.js is not needed.

## Configuration
#configuration

- **Rust toolchain:** `stable-x86_64-pc-windows-msvc`, minimal profile, plus `clippy` (code checks) and `rustfmt` (formatting).
- **PATH:** rustup added `%USERPROFILE%\.cargo\bin` to the user `PATH`. Terminals that were already open need a restart.
- **Build Tools components:** `Microsoft.VisualStudio.Component.VC.Tools.x86.x64` and `Microsoft.VisualStudio.Component.Windows11SDK.26100` only.
- **App settings:** `app/src-tauri/tauri.conf.json` (window, screens folder) and `app/src-tauri/Cargo.toml` (packages, small release build).
- **Not in Git:** the build output in `app/src-tauri/target/`. It can grow to several GB; `cargo clean` empties it.

### Install again on another Windows computer
#setup

```powershell
winget install --id Microsoft.VisualStudio.2022.BuildTools -e --override "--passive --wait --norestart --add Microsoft.VisualStudio.Component.VC.Tools.x86.x64 --add Microsoft.VisualStudio.Component.Windows11SDK.26100"
winget install --id Rustlang.Rustup -e --override "-y --default-host x86_64-pc-windows-msvc --default-toolchain stable --profile minimal -c clippy -c rustfmt"
```

Open a new terminal, then:

```powershell
cargo install tauri-cli --version "^2" --locked
```

## Build and run
#tauri #cargo

Run these in `10-projects/workboard/app/src-tauri`:

| Command | What it does |
| ------- | ------------ |
| `cargo tauri dev` | Runs the app for development |
| `cargo build --release` | Builds `target/release/workboard.exe` (first build about 6 minutes) |
| `cargo build --profile quick` | Builds `target/quick/workboard.exe`, faster to rebuild after small changes |
| `cargo clippy` | Checks the code |
| `cargo clean` | Deletes the build output to free disk space |

In `10-projects/workboard/app`, `.\measure.ps1` measures the release build in about a minute.

## Measurements
#performance

Release build on 2026-12-29, on one Windows 11 computer (8 logical processors, 64 GB memory). Three starts each, all processes of the app added together, including the web view.

| Measure | Target | Bare window | Prototype board | Board with 500 cards |
| ------- | ------ | ----------- | --------------- | -------------------- |
| Memory (private working set) | under 150 MB | 64-66 MB | 72-77 MB | 110-132 MB |
| Processor when idle, share of the whole computer | about 0% | 0.04-0.18% | 0.04-0.10% | 0.04-0.31% |
| Start until the page has loaded | under 2 s | 0.6-0.8 s | 0.7-0.8 s | 1.4-1.9 s |
| Processes left after closing | 0 | 0 | 0 | 0 |

- **Private working set** is memory in use by this app alone. Memory reserved by Windows for the app (committed) is higher: about 150, 180-185 and 218-239 MB.
- Not measured: images, long sessions, smoothness while dragging in the app, slower computers, and the first start after a reboot.
- The 500-card start is close to the limit. Drawing only the cards in view would help.


## Remove
#setup

- Rust and the Tauri tool: `rustup self uninstall`
- Build Tools: Windows Settings, Installed apps, Visual Studio Build Tools 2022
- Data saved by the test app: `%LOCALAPPDATA%\org.workboard.test`

## Not set up yet

- **Linux:** needs a Linux computer or virtual machine with WebKitGTK.
- **Android:** needs Android Studio with the SDK and NDK, and about 10 GB or more of disk space (estimate).

## Related

- [[Workboard Roadmap]]
