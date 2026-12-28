# Instructions for Claude

This repo is the user's working folder and Obsidian vault. Put new work here, filed using the system below. Don't scatter files elsewhere on the machine.

## Where things go

- `00-inbox/`: only when the right home is genuinely unclear. Say so to the user.
- `10-projects/<project-name>/`: anything belonging to a project. Every project gets a `README.md`.
- `20-reference/<topic>/`: reusable notes and guides (for example `20-reference/ai/`).
- `30-templates/`: templates. Start new notes from `note-template.md` and new projects from `project-template.md`.
- `90-archive/`: finished or abandoned work. Move it here with `git mv`, never delete it.

## Rules

- Folder names: lowercase-with-hyphens. Note file names: readable titles.
- Give every note YAML front matter: `title`, `tags`, `created` (YYYY-MM-DD) and `status` (`draft` | `active` | `reference` | `done` | `archived`).
- Use Obsidian-style `[[links]]` between notes, and standard Markdown links in README files so they work on GitHub.
- When you add, move or archive something, update the "Current contents" section of the root `README.md`.
- Move files with `git mv` so their history is kept.
- Use small, descriptive commits (`docs: add workboard roadmap`, `chore: archive old draft`).
- The repo is **public**. Never commit secrets, credentials or private personal details.
