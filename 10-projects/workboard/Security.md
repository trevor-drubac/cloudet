---
title: Workboard Security
tags: [project, workboard, security, privacy]
created: 2027-01-02
status: active
---

# Workboard Security

What protects your boards in the test apps, what does not yet, and how to check it. The plan is in [[Workboard Roadmap]].

## What protects you now

| Risk | Protection |
| ---- | ---------- |
| Workboard sends your notes somewhere | The page may not contact any outside address (content security policy). It has no accounts, tracking or update check. On Android, the web view's usage reports are switched off. |
| Text or a file on a board runs as a program | In the apps, only Workboard's own script may run, checked by its fingerprint. Everything you type is shown as plain text. |
| A website gets at your boards, files or calendar | Links open in your browser. The app window refuses to show any page but Workboard, and the app's functions only answer Workboard. |
| A link starts a program or opens a local file | Only `http` and `https` addresses open. |
| Other apps read your boards | On Android, they are in the app's private storage and left out of cloud backups. On a computer, they are in your user folder. |
| An appointment is left behind | The file for the calendar app is in your own user folder, and is removed the next time Workboard starts. |
| A package with a known problem | `app/check-packages.ps1` compares all packages with the public list at osv.dev. |

## What does not protect you yet

- **Boards and diary are not encrypted.** Anyone who can use your computer account can read them. Until diary encryption exists (Milestone 2), lock your screen and encrypt the disk (BitLocker on Windows).
- **The apps are test builds.** The Windows app is not signed, and the Android app is signed with a test key. Both need proper signing before a public release.
- **Jackson 2.15.3**, a library that Tauri brings into the Android app, has known problems. They need hostile data sent to the library. Only Workboard's own page can reach it, so the risk is low, but it should be updated.
- **Nobody independent has tested the apps.**
- **In a browser,** the prototype is less strict: the script fingerprint and the link rules only work in the apps.

## How it was checked (2 January 2027)

- Windows, in the real app: added scripts, `eval`, outside requests, new windows, leaving Workboard, and opening programs or local files were all refused. Saving, exporting and links still work.
- `cargo test` covers which links and pages are allowed.
- Android: the same rules are built in, but have not been tried on a phone.
- Linux has not been tested.
