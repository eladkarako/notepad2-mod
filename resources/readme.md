# resources

Everything in this folder supports the application but is not application source code.

| Folder | Purpose |
| --- | --- |
| `icons/` | Icons, cursors and toolbar bitmaps embedded by the resource compiler. |
| `manifest/` | The application manifest embedded into `notepad2.exe`. |
| `config/` | Default portable configuration (`notepad2.ini`). |
| `tools/` | Node.js build, version, lint and maintenance tooling plus `.cmd` wrappers. |
| `skills/` | Markdown guidance for AI agents and contributors working on this project. |

The application itself lives in `src/`, the Scintilla component in `scintilla/`,
and build outputs are written to `bin/` (ignored by git).

See `tools/readme.md` for the command reference and `skills/readme.md` for the
project rules.
