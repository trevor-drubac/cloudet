# Cloudet

My working vault: projects, reference notes and drafts, kept as plain Markdown. It opens as an [Obsidian](https://obsidian.md/) vault and reads fine on GitHub.

## How it's organized

Top-level folders are numbered so they sort in a fixed order:

| Folder | What goes here |
| ------ | -------------- |
| [`00-inbox/`](00-inbox/) | New, unsorted material. Clear it regularly by moving items to their real home. |
| [`10-projects/`](10-projects/) | Active projects, each in its own subfolder (`10-projects/<project-name>/`). |
| [`20-reference/`](20-reference/) | Long-lived notes and guides, grouped by topic (`20-reference/<topic>/`). |
| [`30-templates/`](30-templates/) | Templates for new notes and projects. |
| [`90-archive/`](90-archive/) | Finished or paused work. Kept, but out of the way. |

## Current contents

### Projects

- [Workboard](10-projects/workboard/README.md): a light, local app for Windows, Linux and Android, for tracking your day on a visual board (prototype stage)
  - [Roadmap](10-projects/workboard/Workboard%20Roadmap.md): milestones from first build to v1.0
  - [Prototype](10-projects/workboard/prototype/index.html): clickable board to try in a browser (download and open the file)
  - [Development environment](10-projects/workboard/Development%20Environment.md): installed tools, configuration, build commands and measurements
  - [Test app](10-projects/workboard/app/): bare Tauri app used to measure memory and start time
- [Neverhood Android](10-projects/neverhood-android/README.md): Android port of the-neverhood-pc, plays your own copy of The Neverhood (tested with the real game in an emulator)
- [Neverhood Standalone](10-projects/neverhood-standalone/README.md): The Neverhood as its own Android app, built on ScummVM's engine, plays your own copy (tested with the full game in an emulator)

### Reference

- [Prompting Sonnet vs Fable](20-reference/ai/Prompting%20Sonnet%20vs%20Fable.md): how to write prompts for each model

## Conventions

- **Folder names:** lowercase-with-hyphens (`10-projects/workboard`).
- **Note names:** readable titles (`Prompting Sonnet vs Fable.md`), since Obsidian links by note name.
- **Front matter:** every note starts with YAML front matter (`title`, `tags`, `created`, `status`). See [`30-templates/`](30-templates/).
- **Status values:** `draft`, `active`, `reference`, `done`, `archived`.
- **Project entry point:** each project folder has a `README.md` that describes it.
- **Moving notes:** done with `git mv` so their history is kept.
