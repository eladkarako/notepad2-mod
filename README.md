# Notepad2-mod

> A portable, Scintilla-based text editor for Windows. This is a maintained fork
> of Florian Balmer's **Notepad2 4.2.25**, with Kai Liu's and other contributors'
> patches, modernized for **Visual Studio 2026** and **long paths**.

| | |
| --- | --- |
| Editor core | Scintilla **5.7.0** + Lexilla **5.6.0**, built as static libraries |
| Toolchain | Visual Studio 2026, toolset `v145` (MSVC 14.52, `_MSC_VER` 1952) |
| Platforms | Windows 10 / 11 on **x86, x64 and ARM64** (Debug and Release) |
| Runtime | None: static CRT (`/MT`), no installer, no MSI; settings in `notepad2.ini` |
| Settings | `notepad2.ini` next to the executable; the name follows the exe name |
| Version | Date based from `version.txt` (`YY.MM.DD`), e.g. `26.12.15` |
| License | [LICENSE](LICENSE) — MIT, Copyright (c) 2026 Elad Karako |

## Quick start

```bat
resources\tools\bin\build-all.cmd     :: x86 + x64 + ARM64, Release
resources\tools\bin\build-x64.cmd     :: x64 Release only
resources\tools\bin\test.cmd          :: compile and run the C tests
resources\tools\bin\check.cmd         :: static code-quality scan
```

Build output lands in `bin\<Platform>\<Configuration>\notepad2.exe`. The
pre-build step regenerates `src\VersionRev.h` from `version.txt` and the git
commit, so every binary is traceable to its source date.

---

## Changes compared to the official Notepad2

This fork keeps the look and feel of the original: the same theme and colours,
the same toolbar bitmaps, the same dialog layouts and the same keyboard-driven
workflow. Everything below is additive or an internal change.

<details>
<summary><b>Editing features inherited from Notepad2-mod</b> (folding, bookmarks, occurrences, completion)</summary>

* **Code folding** — fold margin, fold/unfold current block, toggle all folds,
  fold state preserved across lexer switches, toolbar button and
  `Ctrl+Shift+F` / `Ctrl+Shift+Alt+F`. Based on Kai Liu's folding patch
  (`ae4769c`).
* **Bookmarks** — toggle, go to next/previous, clear all, background markers
  with alpha (`Ctrl+F2`, `F2`, `Shift+F2`, `Alt+F2`). Bookmark Edition merged in
  `f6cf3b5`; jumping to a bookmark unfolds its block.
* **Mark all occurrences** — highlights every match of the word under the caret
  with an indicator, up to 2000 matches, with match-case and whole-word options
  (`cd5e8de`, `d445988`, `53e58e5`).
* **Word auto-completion** — completes words already present in the document
  from the View menu (`4b32fbc`). Closes the completion list when the option is
  turned off (`0fce749`).
* **Default encoding is UTF-8** for new documents (fork change `a3ee583`), with
  the encoding selector still available for ANSI, OEM and UTF-16.
* **Hidden commands** — reload as UTF-8 / ANSI / OEM, reload without FileVars,
  reload defaults, launch web template, browse for file, enclose selection with
  braces/brackets/quotes/backticks, delete line left/right, delete word
  left/right, update timestamps, open the `.ini`, show command-line help
  (`7992ed6`).
* **NFO ANSI art support** — OEM code page and box-drawing friendly rendering
  for ASCII art files (patch by Kai Liu).
* **Notepad replacement** — an optional, clean registry-based association that
  is only touched when explicitly enabled; normal use stays fully portable in
  the local `.ini`.

</details>

<details>
<summary><b>38 syntax highlighting schemes</b></summary>

`Default`, `ANSI Art`, `Apache Config`, `ASM`, `AutoHotkey`, `AutoIt3`,
`AviSynth`, `Batch`, `C/C++`, `C#`, `CMake`, `CoffeeScript`, `CSS`, `Diff`,
`HTML`, `INI/Configuration`, `Inno Setup`, `Java`, `JavaScript`, `LaTeX`, `Lua`,
`Makefile`, `Markdown`, `NSIS`, `Pascal`, `Perl`, `PowerShell`, `Python`,
`Resource Script`, `Ruby`, `Shell/Bash`, `SQL`, `Tcl`, `VBScript`, `Visual
Basic`, `XML`, `YAML`, `VHDL`.

Languages added by this fork: AutoHotkey (`555cefa`), AutoIt3, Bash, LaTeX and
Tcl (`041608d`), Inno Setup and NSIS (`a5a6f44`), Lua (`81a06cb`), Ruby
(`a24ac44`), CMake (`3efd9b4`), Markdown (`390832d`), YAML (`0dfd129`), VHDL
(`1dead66`), AviSynth (`b4cecff`), CoffeeScript (`508b0da`). Keyword and style
tables are maintained in `src/Styles.c` and `lexilla/lexers/`.

</details>

<details>
<summary><b>Keyboard shortcuts that differ from Notepad2</b></summary>

| Shortcut | Action |
| --- | --- |
| <kbd>Ctrl+Alt+F2</kbd> | Expand selection to the next match |
| <kbd>Ctrl+Alt+Shift+F2</kbd> | Expand selection to the previous match |
| <kbd>Ctrl+Shift+Enter</kbd> | New line with the auto-indent option toggled |
| <kbd>Ctrl+F2</kbd> | Toggle bookmark |
| <kbd>F2</kbd> | Go to the next bookmark |
| <kbd>Shift+F2</kbd> | Go to the previous bookmark |
| <kbd>Alt+F2</kbd> | Clear all bookmarks |
| <kbd>Ctrl+Shift+F</kbd> | Toggle all folds |
| <kbd>Ctrl+Shift+Alt+F</kbd> | Toggle code folding |

</details>

---

## Modernization pass (2026)

The sections below describe everything this (2026) maintenance pass changed in
the source tree, in enough detail to rebuild or review it. Each theme appears
again as one-line entries in the [technical changelog](#technical-changelog).

<details>
<summary><b>Toolchain: Visual Studio 2026, toolset v145, x86 / x64 / ARM64</b></summary>

* The solution `build/Notepad2.sln` and all three projects
  (`src/Notepad2.vcxproj`, `scintilla/Scintilla.vcxproj`,
  `lexilla/Lexilla.vcxproj`) target toolset **`v145`** (MSVC 14.52,
  `_MSC_VER` 1952) and the Windows SDK installed with the Desktop C++ workload.
* Configurations are `Debug|Win32`, `Release|Win32`, `Debug|x64`,
  `Release|x64`, `Debug|ARM64`, `Release|ARM64`. The old VS2017 XP toolset
  (`v141_xp`) and WDK builds are gone.
* Both static libraries build before the application and link with the static
  CRT, so the shipped executable has no VC++ redistributable dependency.
* `GetVersion()` was replaced with a runtime `RtlGetVersion` lookup from
  `ntdll.dll`; deprecated version APIs no longer produce warnings or wrong
  results on current Windows.
* The application manifest moved to `resources/manifest/app.manifest` and is
  embedded through `src/Notepad2.rc` (`RT_MANIFEST 1`, `GenerateManifest=false`).
  It declares Per-Monitor V2 DPI awareness, `longPathAware`, `asInvoker` and
  `supportedOS` IDs from Vista through Windows 11, so the process opts into
  modern shell and file-system behaviour.
* The stack reserve is **2 MB** (`/STACK:2097152`) because the dialog fix below
  needs headroom for the window procedure's re-entrant call chain.

</details>

<details>
<summary><b>Release profile: as aggressive as a Cargo release build</b></summary>

The three Release configurations are tuned like a Rust `[profile.release]`:

| Cargo setting | MSVC equivalent | Effect |
| --- | --- | --- |
| `codegen-units = 1`, `lto = true` | `/GL` + `/LTCG` | Whole-program optimization across the app, Scintilla and Lexilla |
| `opt-level = 3` | `/O2` + `/Ot` | Speed first: inlining, loop and branch optimization |
| `debug = false`, `strip = true` | `GenerateDebugInformation=false`, `DebugInformationFormat=None` | No PDB, no COFF symbols in the shipped binary |
| `incremental = false` | `LinkIncremental=false` (`/INCREMENTAL:NO`) | Deterministic, from-scratch Release links |
| `panic = "abort"` | not applicable | The app is C and does not unwind; the C++ units keep `/EHsc` because Scintilla throws exceptions by design |
| `rpath = false` | not applicable | PE imports have no runtime search path |

Additional flags kept on: `/Oi` (intrinsics), `/GF` (string pooling), `/Gy`
(function-level linking), `/OPT:REF` + `/OPT:ICF`, `/RELEASE`, `/CHECKSUM` and
`/MERGE:.rdata=.text`. A clean Release build takes roughly a minute; the trade
is a larger binary (+~100 KB) for measurably faster code, exactly like
`opt-level = 3` versus `opt-level = "s"`. The full table lives in
`resources/skills/build-and-release.md`.

</details>

<details>
<summary><b>Allocator: mimalloc 3.4.5 replaces the CRT heap</b></summary>

* `mimalloc/` vendors **mimalloc 3.4.5** (MIT) with only `include/`, `src/`,
  `LICENSE` and `upstream-readme.md`; the upstream CMake and Visual Studio
  projects are not part of the tree.
* `mimalloc/NP2Mimalloc.c` is the only file this project adds. It includes
  `src/static.c`, defines `MI_MALLOC_OVERRIDE` and is compiled as C++ (the mode
  upstream uses for its own static-override projects), so `malloc`, `free`,
  `realloc`, `calloc`, `_recalloc`, the `_aligned_*` family, `_msize` and C++
  `new`/`delete` resolve to mimalloc.
* The object is compiled into the three **Release** configurations only. Debug
  keeps `/MTd` and the debug CRT: `_malloc_dbg` / `_free_dbg` must stay paired,
  and mixing them with mimalloc hangs while the CRT tears down its per-thread
  data. `NP2Mimalloc.c` rejects an accidental debug-CRT build with `#error`.
* In Release the object is compiled directly into `notepad2.exe`, so its
  definitions win over the CRT archives at link time. There is no DLL, import
  library or installer change, and the static CRT (`/MT`) is kept.
* `resources/tools/tests/mimalloc-override.c` compiles the same translation
  unit with `/MT` and checks with `mi_check_owned` that each C entry point
  really returns mimalloc memory.

</details>

<details>
<summary><b>Tooling: dependency-free Node.js build, version, check, lexlink and test commands</b></summary>

Everything lives in `resources/tools` and uses only the Node.js standard
library — no `npm install`, no runtime download, works offline.

```
resources/tools/
  tools.js        command dispatch
  lib/            reusable modules: build, checks, exec, fsx, lexlink,
                  logger, paths, test, version, vs
  bin/            thin .cmd wrappers, one per command
  tests/          self-contained C tests (see Testing)
```

| Command | What it does |
| --- | --- |
| `build [arch] [config] [target]` | Locates Visual Studio with `vswhere.exe` (override with `VS_INSTALL`), runs MSBuild with `/m`. Architectures: `x86`, `x64`, `arm64`, `all`. |
| `clean`, `rebuild` | Same argument handling as `build`. |
| `version` | Reads `version.txt` (`YY.MM.DD`) and the git short hash, writes `src/VersionRev.h`. Runs automatically as a pre-build event. |
| `check` | Scans `src/` for ANSI Win32 APIs, `MAX_PATH`, trailing whitespace and mixed line endings; supports `// check:allow <rule>` opt-outs and `--strict`. |
| `lexlink` | Comments out lexer modules that Notepad2 does not use in `lexilla/src/Lexilla.cxx`; `--check` is a dry run. |
| `test [name]` | Compiles and runs `tests/*.c` with the product's flags; see Testing. |
| `info` | Prints Node.js and Visual Studio details (useful in bug reports). |

The `check` tool is what keeps the portability rules honest: all ANSI APIs are
listed explicitly, comments are stripped before scanning, and every rule can be
silenced on a single line when a narrow Win32 function has no wide variant.

</details>

<details>
<summary><b>Long paths: no <code>MAX_PATH</code> left in the application</b></summary>

`src/PathHelper.c` / `src/PathHelper.h` provide a small layer over the Win32
path APIs with a single limit, `MAX_PATH_LONG` (32767 characters). All
application buffers that can hold a file-system path use it, and `check` reports
zero `MAX_PATH` uses in `src/`.

* **Conversion** — `PathToExtendedPath` / `PathFromExtendedPath` translate
  `C:\x` to `\\?\C:\x` and `\\server\share` to `\\?\UNC\server\share` (and
  back), leaving relative paths alone.
* **File APIs** — `PathCreateFile`, `PathGetFileAttributes`,
  `PathSetFileAttributes`, `PathFileExistsLong` and `PathFindFirstFile`
  transparently switch to the extended form at or beyond `MAX_PATH`.
* **Path arithmetic** — `PathAppendLong`, `PathRemoveFileSpecLong`,
  `PathRenameExtensionLong`, `PathGetModuleFileName`,
  `PathExpandEnvironmentStrings` and `PathCreateDirectoryTree` avoid the
  260-character ceiling of the SHLWAPI equivalents.
* **Canonicalization** — `PathCanonicalizeLong` uses `GetFullPathNameW` instead
  of `PathCanonicalize`, which silently truncates at `MAX_PATH`.
* **Coverage** — file load/save (`src/Edit.c`), open/save dialogs and the
  directory picker (`src/Dialogs.c`), the directory list (`src/Dlapi.c`), style
  import/export (`src/Styles.c`), window title/MRU/`.lnk` resolution
  (`src/Helpers.c`), and command line, drag-and-drop, single-instance
  `COPYDATA`, favourites, recent files, launch and run (`src/Notepad2.c`).
* **Safety** — buffers that receive data from another process (dropped files,
  `WM_COPYDATA`) are validated and copied to the heap before use.
* **Tests** — `manifest-long-path` loads the embedded `RT_MANIFEST` and asserts
  `longPathAware`, PerMonitorV2, `asInvoker` and the Windows 10/11 entry;
  `long-path-open` creates a 433-character path, opens it through the real
  executable, and removes the whole tree afterwards.

Long paths also require the `longPathAware` manifest entry above and, on
Windows 10, the machine-wide `LongPathsEnabled` policy for some APIs; the
application itself never needs a policy change to open files through `\\?\`.

</details>

<details>
<summary><b>Scintilla 5.7.0 and Lexilla 5.6.0</b></summary>

The vendored editor was upgraded from the Scintilla 3.7 era to the current
split layout:

* `scintilla/` contains only the **core** (`src`, `include`, `win32`,
  `scripts`, docs) and builds `Scintilla.lib`.
* `lexilla/` contains `include`, `src` (`Lexilla.cxx` catalogue), `lexlib`,
  `lexers`, docs and scripts and builds `Lexilla.lib`.
* `src/Styles.c` was adapted to the SciLexer 5 `SCI_*` API and the Lexilla
  catalogue; the 38 schemes and their style IDs were preserved.
* The Notepad2-owned **AutoHotkey** lexer (`lexilla/lexers/LexAHK.cxx`) is not
  part of Lexilla. Its language ID (`SCLEX_AHK` = 200) and 21 style IDs live in
  `lexilla/include/Notepad2Lexers.h`, and `src/ScintillaBridge.cpp` registers it
  at startup with `AddStaticLexerModule(&lmAHK)`. The values must stay stable
  because they are stored in user style configurations.
* `lexlink` keeps the static library small by commenting out unused modules in
  `lexilla/src/Lexilla.cxx`; run it after adding or removing a lexer.
* Unused lexers and obsolete vendor files were removed, including the
  `CPP-no-case` lexer (`04885fe`).

</details>

<details>
<summary><b>Stability: the dialog-dismissal crash and the stack overflow behind it</b></summary>

Dismissing **any** modal dialog (Esc or OK) used to close the whole
application. The cause was a notification feedback loop:

1. The modal dialog closes and Windows re-activates the main window.
2. `WM_SETFOCUS` reaches `MainWndProc`, and Scintilla sends
   `WM_COMMAND` with `SCEN_SETFOCUS` (512) in `HIWORD(wParam)`.
3. `MsgCommand` did not expect `SCEN_*` notifications and re-entered itself
   with very large frames — `MsgCommand` alone used `0x48640` bytes.
4. A few nested frames exhausted the default 1 MB stack: `0xC00000FD`
   (`STATUS_STACK_OVERFLOW`), surfaced to the user as `0xC000041D`.

Fixes:

* `WM_COMMAND` now ignores `SCEN_SETFOCUS` / `SCEN_KILLFOCUS`; they are
  notifications, not commands.
* Large command bodies were extracted into helpers (`HandleDropFiles`,
  `HandleCopyData`, `CommandFileBrowse`, `CommandFileNewWindow`,
  `CommandFileLaunch`, `CommandFileRun`, `CommandFileOpenFavorite`,
  `CommandFileRecent`, `CommandEditInsertFilename`, `CommandWebAction`,
  `FileLoadCurrentPath`). `MsgCommand`'s frame dropped from `0x48640` to
  `0x1AE0` bytes.
* Long-path buffers in those helpers are heap-copied instead of living on the
  stack, and the reserve is 2 MB as a safety margin.
* `resources/tools/tests/dialog-lifecycle.c` reproduces the original scenario:
  it launches the real executable and opens/dismisses 17 modal dialogs,
  checking after each one that the process is still alive.

</details>

<details>
<summary><b>Robustness: allocation and event failures stop the operation</b></summary>

This sweep does not change normal behaviour; it turns silent NULL or
`INVALID_HANDLE_VALUE` dereferences into a captured error and an orderly
failure.

* `src/Dialogs.c`: the `FileMRU` dialog checks its `ICONTHREADINFO` allocation
  and both events before publishing the window property; `WM_DESTROY` and the
  refresh path tolerate a missing property. `InfoBox` checks its 1 KiB message
  buffer.
* `src/Dlapi.c`: `DirList_Init` allocates the property only after both events
  exist, every `DirList_*` entry point handles a missing property, and the
  per-item `LV_ITEMDATA` / `DC_ITEMDATA` allocations and `IL_Create` free the
  PIDL and skip the item instead of writing through NULL.
* `src/Edit.c`: text conversion, clipboard read/append, file-load conversion
  buffers, and the find-dialog clipboard/selection buffers are checked.
  `EditCopyAppend` always owns and frees `pszTextW`; a failed
  `SetClipboardData` frees `hNew`.
* `src/Styles.c`: both 32 KiB style-section buffers are checked before
  `LocalSize`.
* These out-of-memory paths cannot be forced deterministically without a
  failing allocator, so they are covered by review rather than a unit test; the
  long-path, dialog, error and mimalloc tests keep the surrounding code
  exercised.

</details>

<details>
<summary><b>Error handling: an anyhow-style chain without allocations</b></summary>

`src/Error.h` / `src/Error.c` implement the useful part of Rust's `anyhow` for a
C program: one thread-local error value that keeps the Win32 root cause and a
short chain of human-readable contexts.

```c
Err_Clear();                                  /* start an operation            */
h = PathCreateFile(path, ...);
if (h == INVALID_HANDLE_VALUE) {
  Err_CaptureLastError();                     /* read GetLastError() now       */
  Err_ContextFormat(L"Creating \"%ls\"", path);
}
...
if (Err_Describe(message, COUNTOF(message)))
  MsgBox(MBWARN, IDS_ERR_SAVEFILE, path);     /* context lines + cause         */
```

* Up to 8 frames of 256 `WCHAR`, plus a `DWORD` code, in `__declspec(thread)`
  storage — recording an error can never fail (no allocation, no I/O).
* `Err_Describe` prints outermost context first and the cause last, and falls
  back to `Windows error N (0x........)` when `FormatMessage` has no text. The
  previous `MsgBox` path passed an uninitialised buffer to `StrTrim` when
  allocation failed.
* The `dwLastIOError` global and its `extern` in `Dialogs.c` are gone. Each
  failing operation captures the code at the call site, where cleanup cannot
  overwrite it.
* Message boxes for `IDS_ERR_LOADFILE`, `IDS_ERR_SAVEFILE`,
  `IDS_CREATEINI_FAIL`, `IDS_WRITEINI_FAIL` and `IDS_EXPORT_FAIL` append the
  chain; other messages are unchanged to keep the UI text familiar.
* Allocation failures are treated as failures on the load, save, export and
  `COPYDATA` paths; a NULL `GlobalAlloc` used to reach `WriteFile` and could
  truncate the destination file. `EditLoadFile` / `EditSaveFile` clear the chain
  on entry so a stale error is never attached to a new dialog.
* Tests: `error-chain.c` (ordering, unknown codes, truncation, clearing, thread
  isolation) and `error-dialog.c` (launches the app with an uncreatable path and
  verifies the dialog names the file, includes the cause, and that dismissing it
  does not kill the process).

</details>

<details>
<summary><b>Versioning, artifact names and configuration</b></summary>

* `version.txt` at the repository root holds a date version in `YY.MM.DD` form
  (`26.12.15`). `resources/tools` turns it into `src/VersionRev.h` with numeric
  macros, `VERSION_DATE` and the git short hash; the file is generated and
  git-ignored.
* The About dialog shows the date version, a 32/64-bit label and the compiler
  (`MSVC 2026`); the commit hash is available in the generated header for
  diagnostics.
* The executable and the settings file are **lowercase** (`notepad2.exe`,
  `notepad2.ini`). The configuration file name is derived from the executable
  base name, so a renamed build looks for its matching `.ini`.
* `resources/config/minimal/notepad2.ini` is the minimal portable default
  (settings, tabs, long-line marking, toolbar layout, single instance). It is
  embedded into the executable as an `RCDATA` resource and written to disk when
  the settings file does not exist yet, so a fresh build starts from this state.
* `resources/config/full/notepad2.ini` is the fully commented reference listing
  every option; it is not embedded and not required at runtime.
* `resources/config/readme.md` documents every section, key, default and style
  value in detail.
* The old SVN revision pipeline (`version.sh`, `update_rev.bat`, SubWCRev
  placeholder substitution) is gone; the date and git hash replace it.

</details>

<details>
<summary><b>Documentation and repository layout</b></summary>

Supporting files are grouped by purpose under `resources/`:

| Folder | Contents |
| --- | --- |
| `resources/icons/` | Application icon, cursors and toolbar bitmaps used by the resource compiler |
| `resources/manifest/` | `app.manifest` embedded into the executable |
| `resources/config/` | Default and reference `notepad2.ini`: `minimal/` (embedded) and `full/` (documented reference) |
| `resources/tools/` | Node.js tooling and `.cmd` wrappers |
| `resources/skills/` | Contributor and AI-agent guidance |

`resources/skills/` contains eleven short documents: workflow and commits,
code style, do-and-do-not, Windows/Unicode rules, portability, performance and
threading, Scintilla and lexers, build and release, testing and quality, error
handling, and the index. They describe the same rules that `check` enforces
mechanically.

</details>

---

## Repository layout

```
Notepad2-mod/
  build/Notepad2.sln          solution (VS2026, v145)
  src/                        application sources (C, plus two C++ units)
    PathHelper.c/.h           long-path wrappers
    Error.c/.h                thread-local error chain
    ScintillaBridge.cpp       registers the bundled AutoHotkey lexer
    Notepad2.rc               resources, version info, manifest reference
  scintilla/                  Scintilla 5.7.0 core  -> Scintilla.lib
  lexilla/                    Lexilla 5.6.0        -> Lexilla.lib
  resources/                  icons, manifest, config, tools, skills
  tests are in resources/tools/tests
  bin/                        build output (ignored by git)
  version.txt                 date version (YY.MM.DD)
  LICENSE                     MIT license
  Notepad2.txt                original Notepad2 4.2.25 manual (historical reference)
```

## Building

Requirements: **Visual Studio 2026** with the *Desktop development with C++*
workload and **Node.js** (for the tooling only; not a runtime dependency).

```bat
resources\tools\bin\build-x64.cmd
resources\tools\bin\build.cmd x64 debug
resources\tools\bin\build-all.cmd
```

The equivalents without wrappers:

```bat
node resources\tools\tools.js build --arch=all --config=release
node resources\tools\tools.js check --strict
node resources\tools\tools.js test
```

Outputs: `bin\x86\Release\notepad2.exe`, `bin\x64\Release\notepad2.exe`,
`bin\ARM64\Release\notepad2.exe` (and the Debug equivalents). The Release
profiles use `/GL` + `/LTCG`, so Release compiles are slower than Debug builds;
that is expected.

<details>
<summary><b>Manual MSBuild invocation</b></summary>

```bat
"C:\Program Files\Microsoft Visual Studio\18\Community\MSBuild\Current\Bin\MSBuild.exe" ^
  build\Notepad2.sln /t:notepad2 /p:Configuration=Release /p:Platform=x64 /m
```

`resources\tools\lib\vs.js` discovers the installation with `vswhere.exe` and
falls back to the standard directories; set `VS_INSTALL` to override it.

</details>

## Testing

`resources/tools/bin/test.cmd` compiles every `resources/tools/tests/*.c` with
the product's flags (`/MT /W4 /WX /DUNICODE /D_UNICODE`), runs it, and reports
pass/fail. Sources listed on a `// uses:` line are compiled alongside the test
from `src/`. Integration tests receive `NP2_TEST_EXE` (the built x64 executable)
and return exit code `77` to skip when the application has not been built.

| Test | Covers |
| --- | --- |
| `path-helper-strings` | Append, remove file spec, rename/add extension, extended-path conversion both ways, canonicalization, environment expansion |
| `path-helper-files` | Creating, writing, finding and deleting a directory tree and file beyond `MAX_PATH` (~386 characters) |
| `dialog-lifecycle` | 17 modal dialogs opened and dismissed against the real executable; regression test for the stack overflow |
| `error-chain` | Error capture, context ordering, unknown codes, truncation, clearing, thread isolation |
| `error-dialog` | Message box for an uncreatable file: names the file, appends the cause, process survives dismissal |

## Configuration and portability

* Drop `notepad2.exe` anywhere; settings are read from `notepad2.ini` in the
  same directory (or from the path the application is started with). Nothing is
  written to the registry during normal use; the optional Notepad-replacement
  toggle is the only feature that stores a value there, and only when chosen.
* A settings file that does not exist is created from the embedded minimal
  configuration (`resources/config/minimal/notepad2.ini`): saving settings,
  single-instance reuse, a tab width of 4, long-line marking at column 80 and
  the standard toolbar. "Save Settings Now" (F7) creates it on demand.
* `resources/config/full/notepad2.ini` is the fully commented reference listing
  every option; it is not required at runtime.
* Builds are portable by design: static CRT, no COM registration, no installer,
  no background services. Optional shell integration (default Notepad
  replacement, jump lists, recent-documents MRU) is opt-in.

## Compatibility and limits

* The UI is intentionally unchanged: same theme, colours, fonts, icons, toolbar
  bitmaps, dialog layouts and menu structure as Notepad2-mod before this pass.
* Supported systems are Windows 10 and 11 on x86, x64 and ARM64. The manifest
  keeps older `supportedOS` IDs for correctness, but older systems are not
  tested or supported.
* Long paths need the `longPathAware` manifest (present) and, on some Windows 10
  builds, the machine policy `LongPathsEnabled`; paths passed through `\\?\`
  work without the policy.
* Release builds ship without a PDB. For symbolicated crash dumps, build with
  `DebugInformationFormat=ProgramDatabase` and `GenerateDebugInformation=true`
  while keeping `/GL /LTCG /O2`; code generation is unchanged.

---

## Technical changelog

One line per change. Prefixes: `+` add, `*` modify, `-` remove. Commit hashes
refer to this repository.

<details>
<summary><b>Build system and toolchain</b></summary>

```
* build/Notepad2.sln: retarget all projects to VS2026 toolset v145 (MSVC 14.52, _MSC_VER 1952), Debug/Release x Win32/x64/ARM64 (6947866)
* src/Notepad2.vcxproj: static CRT /MT, /W4, GenerateManifest=false, resources and manifest via rc, /STACK:2097152 (6947866, 9c751f9)
* scintilla/Scintilla.vcxproj, lexilla/Lexilla.vcxproj: static libraries, /MT, rebuild before the app (6947866, f087f31)
* Release: /O2 /Ot /Oi /GL /LTCG /GF /Gy /OPT:REF /OPT:ICF /RELEASE /CHECKSUM /MERGE:.rdata=.text, /INCREMENTAL:NO, no PDB (5d5208b)
* src/Notepad2.c: GetVersion() replaced with a runtime ntdll!RtlGetVersion lookup for the OS version flag (6947866)
+ resources/manifest/app.manifest: PerMonitorV2 DPI, longPathAware, supportedOS Vista..Windows 11, asInvoker (6947866)
- build: appveyor.yml, distrib/ (Inno Setup, icons), res/, __use/, build/*.bat (VS2017, WDK, installer, zip, sign, coverity) (6947866)
- build: version.sh, update_rev.bat, SubWCRev revision substitution and SVN keyword remnants (6947866, 6a4743f)
```

</details>

<details>
<summary><b>Allocator</b></summary>

```
+ mimalloc/: vendored mimalloc 3.4.5 (include, src, MIT LICENSE, upstream readme) (67ae0f5)
+ mimalloc/NP2Mimalloc.c: single-source static override, MI_MALLOC_OVERRIDE, compiled as C++ with third-party warnings suppressed (67ae0f5)
* Release: malloc, free, realloc, calloc, _recalloc, _aligned_*, _msize and C++ new/delete use mimalloc; /MT is unchanged (67ae0f5)
* Debug: keeps /MTd and the debug CRT; the override is not linked there (b5d86cc)
- Debug: _expand workaround removed; an accidental debug-CRT build now stops with #error (b5d86cc)
```

</details>

<details>
<summary><b>Tooling</b></summary>

```
+ resources/tools/tools.js: build, clean, rebuild, version, check, lexlink, test, info, help dispatch (24790ab)
+ resources/tools/lib/{build,checks,exec,fsx,lexlink,logger,paths,test,version,vs}.js: dependency-free CommonJS modules (24790ab, d1c1641)
+ resources/tools/bin/*.cmd: one thin wrapper per command, no logic (24790ab)
+ build/clean/rebuild: vswhere-based VS discovery (VS_INSTALL override), arch/config/target parsing, MSBuild /m (24790ab)
+ version: version.txt date + git short hash -> src/VersionRev.h, run as a pre-build event (24790ab, 6a4743f)
+ check: ANSI API list, MAX_PATH, trailing whitespace, mixed line endings; // check:allow opt-outs; --strict (24790ab, e48bc78)
+ test: compiles tests/*.c with /MT /W4 /WX, resolves // uses: under src/, exports NP2_TEST_EXE, 77=skip (d1c1641)
+ lexlink: comments out unused modules in lexilla/src/Lexilla.cxx; --check dry run (24790ab, f087f31)
* resources/tools/lib/checks.js: inline allowance parser with per-rule suppression (e48bc78)
```

</details>

<details>
<summary><b>Long paths</b></summary>

```
+ src/PathHelper.h: MAX_PATH_LONG 32767 replaces MAX_PATH for complete paths (7a6f004)
+ src/PathHelper.c: PathToExtendedPath / PathFromExtendedPath (\\?\C: and \\?\UNC\), PathCreateDirectoryTree (7a6f004)
+ PathHelper: PathCreateFile, PathGetFileAttributes, PathSetFileAttributes, PathFileExistsLong, PathFindFirstFile switch to \\?\ at/over MAX_PATH (6394c68)
+ PathHelper: PathAppendLong, PathRemoveFileSpecLong, PathRenameExtensionLong, PathGetModuleFileName, PathExpandEnvironmentStrings (7a6f004)
* src/Helpers.c: PathCanonicalizeLong uses GetFullPathNameW instead of the MAX_PATH-limited SHLWAPI PathCanonicalize (8cd330c)
* src/Helpers.c: window title, MRU and .lnk resolution use MAX_PATH_LONG buffers (be3accd)
* src/Dialogs.c: browse/open/save buffers are MAX_PATH_LONG; directory picker long-path aware (91d828e)
* src/Dlapi.c: directory listing via PathFindFirstFile with long buffers (91d828e)
* src/Edit.c: file load/save use PathCreateFile and MAX_PATH_LONG text buffers (6394c68)
* src/Styles.c: style import/export and INI paths long-path aware (91d828e)
* src/Notepad2.c: command line, drag-and-drop, single-instance COPYDATA, favourites, recent files, launch/run use MAX_PATH_LONG and heap copies (d972abe, 9c751f9)
- src: every MAX_PATH declaration removed; check reports zero (7a6f004..d972abe)
```

</details>

<details>
<summary><b>Scintilla and Lexilla</b></summary>

```
+ scintilla/: Scintilla 5.7.0 core only, built as Scintilla.lib (f087f31)
+ lexilla/: Lexilla 5.6.0 (include, src, lexlib, lexers, doc, scripts), built as Lexilla.lib (f087f31)
+ lexilla/include/Notepad2Lexers.h: SCLEX_AHK 200 and 21 SCE_AHK_* style IDs kept stable (f087f31)
+ src/ScintillaBridge.cpp: AddStaticLexerModule(&lmAHK) registers the bundled LexAHK.cxx (f087f31)
* src/Styles.c: 38 schemes adapted to the Lexilla/SciLexer 5 SCI_* API and catalogue (f087f31)
- scintilla: unused lexers, extra docs/binaries and the CPP-no-case lexer removed; Lexilla.cxx pruned by lexlink (f087f31, 04885fe)
```

</details>

<details>
<summary><b>Stability and stack usage</b></summary>

```
* src/Notepad2.c (WM_COMMAND): ignore SCEN_SETFOCUS / SCEN_KILLFOCUS so Scintilla focus notifications cannot re-enter MsgCommand (9c751f9)
* src/Notepad2.c: HandleDropFiles, HandleCopyData, CommandFile*, CommandEditInsertFilename, CommandWebAction, FileLoadCurrentPath extracted from MsgCommand (9c751f9)
* MsgCommand stack frame 0x48640 -> 0x1AE0 bytes; /STACK:2097152 absorbs dialog-owner re-activation (9c751f9)
```

</details>

<details>
<summary><b>Robustness</b></summary>

```
* src/Dialogs.c: FileMRU allocation and both events checked, missing property tolerated, InfoBox message buffer checked (468f32d)
* src/Dlapi.c: DirList_Init property/events, every DirList entry point, LV/DC item allocations and IL_Create checked (468f32d)
* src/Edit.c: conversion, clipboard, find-dialog and load buffers checked; EditCopyAppend owns/frees pszTextW; failed SetClipboardData frees hNew (468f32d)
* src/Styles.c: 32 KiB style section buffers checked (468f32d)
```

</details>

<details>
<summary><b>Error handling</b></summary>

```
+ src/Error.h/.c: thread-local 8 x 256 WCHAR context chain plus Win32 code, zero allocation; Err_Clear/Occurred/Capture/CaptureLastError/Context/ContextFormat/ContextLastError/Describe (08fdd8b)
* src/Dialogs.c: MsgBox appends Err_Describe to IDS_ERR_LOADFILE/SAVEFILE/CREATEINI_FAIL/WRITEINI_FAIL/EXPORT_FAIL, with a "Windows error N (0x........)" fallback (08fdd8b)
- src: dwLastIOError global and its extern in Dialogs.c removed (08fdd8b)
* src/Edit.c: Err_Clear on load/save, nine GetLastError sites replaced, GlobalAlloc guards for text buffers (08fdd8b)
* src/Notepad2.c: Err_Clear in FileLoad/FileSave; INI write/create and new-file create capture; COPYDATA validates cbData and checks LocalAlloc (08fdd8b)
* src/Styles.c: export writes capture errors; 32 KiB section buffer allocation guarded (08fdd8b)
* src/Notepad2.c: Windows 2000 check uses the error chain instead of a raw FormatMessage allocation (08fdd8b)
```

</details>

<details>
<summary><b>Versioning, naming and configuration</b></summary>

```
+ version.txt: date version YY.MM.DD, currently 26.12.15 (6a4743f)
+ src/VersionRev.h (generated, git-ignored): VERSION_DATE, VERSION_HASH, numeric macros for the rc file and About (6a4743f)
* src/Version.h, src/Notepad2.ver, src/Notepad2.rc: date-based version strings; About shows date version, compiler and 32/64-bit label (6a4743f)
* artifacts: lowercase notepad2.exe and notepad2.ini; settings file name follows the executable base name (6a4743f)
* resources/config/notepad2.ini: minimal portable default config shipped with builds (6947866, 6a4743f)
```

</details>

<details>
<summary><b>Tests</b></summary>

```
+ resources/tools/tests/path-helper-strings.c: append, remove spec, rename extension, extended-path conversion, canonicalize, expand (d1c1641)
+ resources/tools/tests/path-helper-files.c: creates, writes, finds and deletes a 386-character tree (d1c1641)
+ resources/tools/tests/dialog-lifecycle.c: opens and dismisses 17 modal dialogs against the real executable (c65848f)
+ resources/tools/tests/error-chain.c: capture, context order, unknown codes, truncation, clearing, thread isolation (08fdd8b)
+ resources/tools/tests/error-dialog.c: uncreatable file -> message box names the file and keeps the cause; process survives (08fdd8b)
+ resources/tools/tests/manifest-long-path.c: reads RT_MANIFEST, checks longPathAware, PerMonitorV2, asInvoker and Windows 10/11 supportedOS (e9ec8a4)
+ resources/tools/tests/long-path-open.c: 433-character path loaded through the real executable (e9ec8a4)
* resources/tools/tests/long-path-open.c: walks the tree with FindFirstFileW to remove it, waits for a terminated application, fails if the tree remains (449f72e)
+ resources/tools/tests/mimalloc-override.c: malloc, calloc, realloc, _msize and _aligned_malloc are mimalloc-owned (67ae0f5)
```

</details>

<details>
<summary><b>Documentation</b></summary>

```
+ resources/skills/: workflow and commits, code style, do-and-do-not, Windows/Unicode, portability, performance/threading, Scintilla/lexers, build/release, testing/quality, error handling, index (bab0736, 08fdd8b, 5d5208b)
+ resources/{icons,manifest,config,tools,skills}/readme.md: purpose and rules per folder (24790ab, bab0736, 6947866)
+ mimalloc/readme.md: vendored version, contents and update steps (this commit)
* resources/skills/build-and-release.md: Cargo-style release profile table and measured binary size (5d5208b)
* resources/skills/testing-and-quality.md: integration tests via NP2_TEST_EXE and exit code 77 (c65848f)
* resources/skills/windows-unicode.md: check:allow opt-outs and .cmd wrappers (71be353)
* resources/tools/readme.md, resources/tools/tests/readme.md: command reference and test rules (24790ab, d1c1641, c65848f, 67ae0f5, e9ec8a4)
+ README.md: this document; merges the former root readmes and documents the allocator, robustness sweep and long-path tests (this commit)
- Readme.md, Readme-mod.txt, Readme.txt: replaced by README.md (this commit)
- resources/config/readme.md: configuration is documented in this README (this commit)
```

</details>

---

## Credits

* [Florian Balmer](http://www.flos-freeware.ch) — original Notepad2
* [Kai Liu](http://code.kliu.org/misc/notepad2/) — patches that shaped this fork
* [RL Vision](http://www.rlvision.com/notepad2/about.asp) — Bookmark Edition
* Aleksandar Lekov, Bruno Barbieri and everyone else on
  [GitHub](https://github.com/XhmikosR/notepad2-mod/graphs/contributors)
* The Scintilla and Lexilla projects

## License and more information

* License: [LICENSE](LICENSE). MIT, Copyright (c) 2026 Elad Karako. The bundled
  Scintilla, Lexilla and mimalloc keep their own license files in their folders.
* Original manual: [Notepad2.txt](Notepad2.txt) — features, keyboard shortcuts,
  regular expression syntax and command-line switches of Notepad2 4.2.25. Its
  build instructions are historical; use this README instead.
* Official Notepad2 site: <http://www.flos-freeware.ch/notepad2.html>
* Code folding guide: <https://github.com/XhmikosR/notepad2-mod/wiki/Code-Folding-Usage>
