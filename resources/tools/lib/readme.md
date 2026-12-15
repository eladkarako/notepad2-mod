# resources/tools/lib

Reusable Node.js modules used by `../tools.js`. Modules must be safe to
`require` without side effects and must only use the Node.js standard library.

| Module | Responsibility |
| --- | --- |
| `paths.js` | Canonical project paths resolved from the repository root. |
| `logger.js` | Small coloured console logger. |
| `exec.js` | Promise wrappers around `child_process.spawn` / `cmd.exe`. |
| `fsx.js` | Filesystem helpers (walk, write-if-changed, ...). |
| `vs.js` | Visual Studio discovery, `vcvarsall.bat` and MSBuild paths, arch mapping. |
| `build.js` | Build matrix orchestration (arch × configuration × target). |
| `version.js` | Generates `src/VersionRev.h` from git history. |
| `checks.js` | Static code-quality scan used by `check`. |
| `lexlink.js` | Prunes unused lexers from Lexilla's `Lexilla.cxx` catalogue. |

Keep functions small and return structured data. Throw `Error` objects with
actionable messages; `tools.js` turns them into a non-zero exit code.
