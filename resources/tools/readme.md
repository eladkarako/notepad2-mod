# resources/tools

Dependency-free Node.js tooling for building and maintaining Notepad2-mod.
No npm packages are used: everything is implemented with the Node.js standard
library so the tools keep working offline and on a clean machine.

## Requirements

* Node.js (any reasonably recent LTS or newer)
* Visual Studio 2026 with the **Desktop development with C++** workload
  (the toolset `v145` / MSVC 14.5x)

Visual Studio is discovered with `vswhere.exe` (with a filesystem fallback).
Set `VS_INSTALL` to override the detected installation path.

## Quick start

Run the wrappers from `bin/` (double-click or from any shell):

```bat
bin\build-all.cmd          :: build x86, x64 and arm64 Release
bin\build-x64.cmd          :: build x64 Release (AVX-512, notepad2.exe)
bin\build.cmd x64 baseline :: build x64 ReleaseBaseline (portable x64, notepad2_baseline.exe)
bin\build.cmd x64 debug    :: build x64 Debug
bin\clean.cmd all release  :: clean all Release outputs
bin\version.cmd            :: regenerate src\VersionRev.h from version.txt
bin\check.cmd              :: static code-quality scan
bin\normalize.cmd          :: rewrite text files as UTF-8 without BOM with CRLF
bin\test.cmd               :: compile and run the C helper tests
bin\info.cmd               :: show toolchain information
```

Or call the script directly:

```bat
node tools.js build --arch=all --config=release --verbose
node tools.js check --strict
```

## Commands

| Command | Description |
| --- | --- |
| `build [arch] [config] [target]` | Build the solution. Defaults to all Release. |
| `clean [arch] [config]` | Clean build outputs. |
| `rebuild [arch] [config]` | Clean then build. |
| `version` | Generate `src/VersionRev.h` from the date in `version.txt` (`YY.MM.DD`). |
| `check` | Scan `src/` for ANSI APIs, `MAX_PATH`, trailing whitespace and mixed line endings, the whole tree for text-format problems, and version.txt/changelog.txt for a matching version heading and a commit hash on every change line, including the upstream history. `--strict` fails on findings. |
| `normalize [--dry-run]` | Rewrite text files as UTF-8 without a BOM with CRLF line endings and one final newline. `--dry-run` only reports. |
| `lexlink` | Enable only the Scintilla lexers used by Notepad2. `--check` is a dry run. |
| `test [name]` | Compile and run the 110 C test programs in `tests/` (51 unit and 59 integration); pass one test name to run just it. |
| `info` | Print Node.js and Visual Studio details. |
| `help` | Print usage. |

Architectures: `x86`, `x64`, `arm64`, `all`.
Configurations: `Debug`, `Release`, `ReleaseBaseline` (`baseline` alias),
`all`. `ReleaseBaseline` is x64 only and produces `notepad2_baseline.exe`;
x64 `Release` produces the optimized AVX-512 `notepad2.exe`.
Targets: `build`, `clean`, `rebuild`.

## Layout

```
tools/
  tools.js        entry point / argument parsing / command dispatch
  lib/            reusable modules (no side effects on require)
  bin/            thin .cmd wrappers around tools.js
  tests/          self-contained C test programs (see tests/readme.md)
```

Each `bin/*.cmd` only forwards to a subcommand, so new variations are one small
file away. Add new behaviour to `lib/`, not to the wrappers.

## Text files

Every text file in the repository, vendored trees included, is UTF-8 without a
byte order mark with CRLF line endings and one final newline. `lib/text.js`
implements the rules (plus "resource scripts stay ASCII", because rc.exe reads
them through `#pragma code_page(1252)`); `check` reports a violation and
`normalize` rewrites the file. Binary assets (`.bmp`, `.ico`, `.cur`, `.png`,
`.jpg`) and the root `bin/` build output are skipped automatically; the wrappers
in `resources/tools/bin` are ordinary text files and are normalized like the
rest.

## Versioning

The version is date based and lives in `version.txt` at the repository root in
`YY.MM.DD` form. `version` (and every build) reads that
file and writes the numeric macros to `src/VersionRev.h`. Do not edit
`VersionRev.h` by hand. If `version.txt` is missing it is created with today's
date.

The version belongs to the build, not to a commit. Several commits made on the
same day share one version; bump `version.txt` when a newer build is produced
(normally when the date changes) and start a new top section in `changelog.txt`
in the same change. The heading of the newest changelog section must equal
`version.txt`, and every change line in the fork and upstream sections must end
with the plain commit hash in parentheses (several hashes, comma separated, when
later commits refined the line); `check` enforces both. Upstream hashes point to
the commit that introduced the release-note line into this repository
(`e5eb2fe` for the 4.1.24 import and earlier notes), not to the original
upstream authoring commit.
