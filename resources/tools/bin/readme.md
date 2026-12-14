# resources/tools/bin

Thin `.cmd` wrappers. Each wrapper only calls `node ..\tools.js <command>` and
forwards every argument (`%*`). This keeps the command list discoverable in
Explorer while all real logic stays in `../lib`.

| Wrapper | Equivalent |
| --- | --- |
| `tools.cmd` | `node tools.js %*` (generic passthrough) |
| `build.cmd` | `node tools.js build %*` |
| `build-all.cmd` | build every architecture, Release |
| `build-x86.cmd` | build x86, Release |
| `build-x64.cmd` | build x64, Release |
| `build-arm64.cmd` | build arm64, Release |
| `clean.cmd` | `node tools.js clean %*` |
| `rebuild.cmd` | `node tools.js rebuild %*` |
| `version.cmd` | regenerate `src\VersionRev.h` |
| `check.cmd` | static code-quality scan |
| `lexlink.cmd` | prune unused Scintilla lexers |
| `info.cmd` | print toolchain information |

To add a variation, copy a wrapper and change the subcommand/arguments. Do not
put logic in the wrappers.
