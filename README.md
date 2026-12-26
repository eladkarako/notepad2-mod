# ![](resources/icons/app.png) Notepad2-mod

a text editor for Windows OS. portable. Scintilla-based.


<br/>
<hr/>

## 👇 download
- [![](resources/icons/windows.png)![](resources/icons/64.png)notepad2_x64.exe](https://github.com/eladkarako/notepad2-mod/releases/latest/download/notepad2_x64.exe) - x64 optimized for new CPUs.
- [![](resources/icons/windows.png)![](resources/icons/64.png)notepad2_baseline_x64.exe](https://github.com/eladkarako/notepad2-mod/releases/latest/download/notepad2_baseline_x64.exe) - x64 unoptimized for newer CPUs (use for old CPUs).
- [![](resources/icons/windows.png)![](resources/icons/arm64.png)notepad2_arm64.exe](https://github.com/eladkarako/notepad2-mod/releases/latest/download/notepad2_arm64.exe) - a.k.a. `aarch64`.
- [![](resources/icons/windows.png)![](resources/icons/32.png)notepad2_x86.exe](https://github.com/eladkarako/notepad2-mod/releases/latest/download/notepad2_x86.exe) - 32bit exe for old machines (can still allocate more than 2GB on newer OS, due to removal of safety flag limitation).

you can rename those to anything you'll like (if you provide your own settings file - make sure the filename matches the exe filename).

<br/>
<hr/>

a modernized maintained fork of Florian Balmer's `Notepad2 4.2.25` (with Kai Liu's and other contributors' patches),  
with deep code migration, to Visual Studio 2026, a lot of bug fixed,  
Windows 11 manifest, long paths, in-program DPI scale control, right-to-left (RTL) support,  
base64 encode/decode, moving most work out of main thread to avoid program freeze when opening/saving large files,  
adding new entries for settings previously only were exposed as `ini` settings (such as date-time timestamp),  
migrating to newest Scintilla and Lexilla (to date), carefully adjusted,  
backward compatibility with old `ini` settings file,  
preserving hot-keys, dialogs, themes, icon, and pretty much ALL the look and feel as classic notepad2,  
one of my most reliable, used program in the last ~15 year!  

### this is the upgrade it deserved.

|             |                                                                                |
|-------------|--------------------------------------------------------------------------------|
| Editor core | Scintilla **5.7.0** + Lexilla **5.6.0**, built as static libraries             |
| Toolchain   | Visual Studio 2026, toolset `v145` (MSVC 14.52, `_MSC_VER` 1952)               |
| Platforms   | Windows 10 / 11 on **x86, x64 and ARM64** (Debug and Release); x64 `Release` is optimized with AVX-512 and `ReleaseBaseline` is the portable x64 build |
| Runtime     | None: static CRT (`/MT`), no installer, no MSI; settings in `notepad2.ini`     |
| Settings    | `notepad2.ini` next to the executable; the name follows the exe name           |
| Version     | Date based from `version.txt` (`YY.MM.DD`); see [changelog.txt](changelog.txt) |

<br/>

#### please help maintain this fork, there are already a lot of tests added for previous bugs found and fixed, and all code-migrations and upgrades done. 👨‍🔬👩‍🔬🔍🔬🐛 Testers Needed!

download the application, or build it yourself (all code exists in repository),  
use your old settings `ini` file, and see if anything breaks,  
try opening/saving files to really long paths, in your localization, see if you can still open those files (older versions used to show `file wasn't found, would you like to create a new empty file in that location`),  
see if opening/saving very large files works for you, as most of the work is off the main thread,  
and gracefully handled, even old multi-core CPUs would manage to open 2GB file pretty fast,  
see if you have any changes in End-Of-Line/Encoding/BOM in one of your files,  
all those are cases which I've already added tests for,  
and please free to add your own (you can suggest features, and open bugs in the repository's issues section above).


<br/>
<hr/>
<br/>


<hr/>
<br/>
<br/>
<br/>

## Quick start

```bat
resources\tools\bin\build-all.cmd     :: x86 + x64 + ARM64, Release
resources\tools\bin\build-x64.cmd     :: x64 Release (AVX-512, notepad2.exe)
resources\tools\bin\build.cmd x64 baseline :: x64 portable baseline (notepad2_baseline.exe)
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
  (ae4769c).
* **Bookmarks** — toggle, go to next/previous, clear all, background markers
  with alpha (`Ctrl+F2`, `F2`, `Shift+F2`, `Alt+F2`). Bookmark Edition merged in
  f6cf3b5; jumping to a bookmark unfolds its block.
* **Mark all occurrences** — highlights every match of the word under the caret
  with an indicator, up to 2000 matches, with match-case and whole-word options
  (cd5e8de, d445988, 53e58e5).
* **Word auto-completion** — completes words already present in the document
  from the View menu (4b32fbc). Closes the completion list when the option is
  turned off (0fce749).
* **Default encoding is UTF-8** for new documents (fork change a3ee583), with
  the encoding selector still available for ANSI, OEM and UTF-16.
* **Hidden commands** — reload as UTF-8 / ANSI / OEM, reload without FileVars,
  reload defaults, launch web template, browse for file, enclose selection with
  braces/brackets/quotes/backticks, delete line left/right, delete word
  left/right, update timestamps, open the `.ini`, show command-line help
  (7992ed6).
* **NFO ANSI art support** — OEM code page and box-drawing friendly rendering
  for ASCII art files (patch by Kai Liu, 213a456).
* **Notepad replacement** — the upstream notepad2-mod installer could register
  an Image File Execution Options entry for `notepad.exe` (aed2301); the
  installer was removed in 6947866, so this fork writes nothing to the registry
  and stays portable in the local `.ini`. The `/z` switch still supports an
  external registry-based replacement.

</details>

<details>
<summary><b>38 syntax highlighting schemes</b></summary>

`Default`, `ANSI Art`, `Apache Config`, `ASM`, `AutoHotkey`, `AutoIt3`,
`AviSynth`, `Batch`, `C/C++`, `C#`, `CMake`, `CoffeeScript`, `CSS`, `Diff`,
`HTML`, `INI/Configuration`, `Inno Setup`, `Java`, `JavaScript`, `LaTeX`, `Lua`,
`Makefile`, `Markdown`, `NSIS`, `Pascal`, `Perl`, `PowerShell`, `Python`,
`Resource Script`, `Ruby`, `Shell/Bash`, `SQL`, `Tcl`, `VBScript`, `Visual
Basic`, `XML`, `YAML`, `VHDL`.

Languages added by this fork: AutoHotkey (555cefa); AutoIt3, Bash, LaTeX and
Tcl (041608d); Inno Setup and NSIS (a5a6f44); Lua (81a06cb); Ruby (a24ac44);
CMake (3efd9b4); Markdown (390832d); YAML (0dfd129); VHDL (1dead66); AviSynth
(b4cecff); CoffeeScript (508b0da). Keyword and style tables are maintained in
`src/Styles.c` and `lexilla/lexers/`.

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
| <kbd>Ctrl+Alt+B</kbd> | Base64 encode selection |
| <kbd>Ctrl+Alt+D</kbd> | Base64 decode selection |
| <kbd>Ctrl+right Shift</kbd> | Switch the editor to RTL layout (when `RTL` is enabled) |
| <kbd>Ctrl+left Shift</kbd> | Switch the editor back to LTR layout (when `RTL` is enabled) |

</details>

---

## Modernization pass (2026)

The sections below describe everything this (2026) maintenance pass changed in
the source tree, in enough detail to rebuild or review it. Each theme appears
again as one-line entries in [changelog.txt](changelog.txt).

<details>
<summary><b>Toolchain: Visual Studio 2026, toolset v145, x86 / x64 / ARM64</b></summary>

* The solution `build/Notepad2.sln` and all three projects
  (`src/Notepad2.vcxproj`, `scintilla/Scintilla.vcxproj`,
  `lexilla/Lexilla.vcxproj`) target toolset **`v145`** (MSVC 14.52,
  `_MSC_VER` 1952) and the Windows SDK installed with the Desktop C++ workload.
* Configurations are `Debug|Win32`, `Release|Win32`, `Debug|x64`,
  `Release|x64`, `ReleaseBaseline|x64`, `Debug|ARM64`, `Release|ARM64`. The old VS2017 XP toolset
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

The **x64 `Release`** build (`bin\x64\Release\notepad2.exe`) is the optimized
build for newer x64 CPUs: it adds `/arch:AVX512` and `/Gw` while keeping the
same `/GL` + `/LTCG`, `/O2`, `/MT`, `/OPT:REF`, `/OPT:ICF`, `/DEBUG:NONE`,
`/DYNAMICBASE`, `/NXCOMPAT` and large-address-aware flags. The x64-only
**`ReleaseBaseline`** configuration keeps the portable x64 baseline instruction
set and produces `bin\x64\ReleaseBaseline\notepad2_baseline.exe`; x86 and ARM64
Release builds remain portable baseline builds.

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
<summary><b>Tooling: dependency-free Node.js build, version, check, normalize, lexlink and test commands</b></summary>

Everything lives in `resources/tools` and uses only the Node.js standard
library — no `npm install`, no runtime download, works offline.

```
resources/tools/
  tools.js        command dispatch
  lib/            reusable modules: build, checks, exec, fsx, lexlink,
                  logger, paths, test, text, version, vs
  bin/            thin .cmd wrappers, one per command
  tests/          self-contained C tests (see Testing)
```

| Command | What it does |
| --- | --- |
| `build [arch] [config] [target]` | Locates Visual Studio with `vswhere.exe` (override with `VS_INSTALL`), runs MSBuild with `/m`. Architectures: `x86`, `x64`, `arm64`, `all`. |
| `clean`, `rebuild` | Same argument handling as `build`. |
| `version` | Reads `version.txt` (`YY.MM.DD`) and the git short hash, writes `src/VersionRev.h`. Runs automatically as a pre-build event. |
| `check` | Scans `src/` for ANSI Win32 APIs, `MAX_PATH`, trailing whitespace and mixed line endings, the whole repository for text-format problems, and `version.txt`/`changelog.txt` for a matching newest version heading and a commit hash on every change line, upstream history included; supports `// check:allow <rule>` opt-outs and `--strict`. |
| `normalize [--dry-run]` | Rewrites every text file as UTF-8 without a BOM with CRLF line endings and one final newline; `--dry-run` only reports. |
| `lexlink` | Comments out lexer modules that Notepad2 does not use in `lexilla/src/Lexilla.cxx`; `--check` is a dry run. |
| `test [name]` | Compiles and runs `tests/*.c` with the product's flags; see Testing. |
| `info` | Prints Node.js and Visual Studio details (useful in bug reports). |

The `check` tool is what keeps the portability rules honest: all ANSI APIs are
listed explicitly, comments are stripped before scanning, and every rule can be
silenced on a single line when a narrow Win32 function has no wide variant.

</details>

<details>
<summary><b>Text format: UTF-8 without a BOM, CRLF line endings</b></summary>

* Every text file in the repository is UTF-8 without a byte order mark with
  Windows (CRLF) line endings and one final newline. That includes the vendored
  Scintilla, Lexilla and mimalloc trees and every document, so a checkout has a
  single encoding and a single line ending everywhere.
* `.gitattributes` checks the tree out as CRLF, and `.editorconfig` states the
  same rules for editors.
* `resources/tools/lib/text.js` implements the policy: no BOM, valid UTF-8, CRLF
  only, one final newline, and ASCII-only `.rc` files. `check` reports a file
  that violates it, `normalize` rewrites the tree in place.
* Binary assets (`.bmp`, `.ico`, `.cur`, `.png`, `.jpg`) and the root `bin/`
  build output are exempt.
* `src/Notepad2.rc` stays ASCII because rc.exe compiles it through `#pragma
  code_page(1252)`; a non-ASCII character would be transcoded by the compiler.
  The two ellipsis characters that had replaced the `.` option token of the
  command-line help are restored.
* The settings files under `resources/config/` are UTF-8 like everything else,
  but the live `notepad2.ini` is still written as UTF-16 LE with a byte order
  mark: the Win32 profile API only treats a file as Unicode when that mark is
  present. `CreateIniFileEx` transcodes the embedded UTF-8 resource whenever it
  seeds a missing settings file, so the file the application creates is
  unchanged.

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
  `PathExpandEnvironmentStrings`, `PathCreateDirectoryTree`,
  `PathQuoteSpacesLong` and `PathUnquoteSpacesLong` avoid the
  260-character ceiling of the SHLWAPI equivalents.
* **Launching** — `PathShellExecuteEx` falls back to `PathCreateProcessLong`
  when the shell refuses to start an `.exe` or `.com` at or beyond `MAX_PATH`
  (ShellExecuteEx returns `SE_ERR_ACCESSDENIED` there, even for the extended
  form). Other verbs (`runas`, `properties`) and document associations are still
  resolved by the shell and remain subject to its `MAX_PATH` limit.
* **Canonicalization** - `PathCanonicalizeLong` uses `GetFullPathNameW` instead
  of `PathCanonicalize`, which silently truncates at `MAX_PATH`.
* **Lookup** - `PathSearchFileLong` replaces `SearchPath`, which is limited to
  `MAX_PATH`: a relative name is looked up next to the executable, in the
  current directory and on `PATH`, in that order, and the result is returned in
  full. The settings-file search (`CheckIniFile`), command line and drag-and-drop
  resolution, single-instance handover and the external browser helper use it.
* **Long names** - `GetLongPathNameEx` expands 8.3 names beyond `MAX_PATH` too,
  by querying through the extended form and stripping the prefix again.
* **Settings file** - the Windows profile API (`GetPrivateProfileString` and
  friends) fails with `ERROR_PATH_NOT_FOUND` on a path at or beyond `MAX_PATH`,
  even when the file exists. `src/IniFile.c` reads and writes the same format
  through `PathHelper` instead: `[section]` and `name=value` lines, `;`
  comments, case-insensitive names, trimmed values, one pair of quotes removed
  on read, in-place updates that keep comments and order, and UTF-16 LE with a
  byte order mark on write. `IniGetStringEx` / `IniSetStringEx` / ... keep
  ordinary paths on the well-tested profile API and switch to the new engine
  only at or beyond `MAX_PATH`.
* **Coverage** — file load/save (`src/Edit.c`), the file and folder dialog
  buffers (`src/Dialogs.c`), the directory list (`src/Dlapi.c`), style
  import/export (`src/Styles.c`), window title/MRU/`.lnk` resolution
  (`src/Helpers.c`), and command line, drag-and-drop, single-instance
  `COPYDATA`, favourites, recent files, launch and run (`src/Notepad2.c`).
* **System dialogs** — the application's own buffers and calls use
  `MAX_PATH_LONG`, but the common item dialogs (`GetOpenFileName`,
  `GetSaveFileName`, `SHBrowseForFolder`) cannot navigate at or beyond
  `MAX_PATH`; files there are opened from the command line, drag-and-drop,
  recent files or the settings file instead.
* **Safety** — buffers that receive data from another process (dropped files,
  `WM_COPYDATA`) are validated and copied to the heap before use.
* **Tests** - `manifest-long-path` loads the embedded `RT_MANIFEST` and asserts
  `longPathAware`, PerMonitorV2, `asInvoker` and the Windows 10/11 entry;
  `path-helper-search` checks the lookup order and a hit on `PATH` beyond
  `MAX_PATH`; `path-helper-process` launches a copy of itself beyond `MAX_PATH`;
  `path-helper-shell` does the same through `PathShellExecuteEx` and checks that
  a short path still goes through the shell; `ini-file` round-trips a settings
  file beyond `MAX_PATH` and compares the new engine with the profile API on the
  reference configuration; `long-path-open` creates a 433-character path, opens
  it through the real executable, and removes the whole tree afterwards.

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
  `CPP-no-case` lexer (04885fe).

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
  it launches the real executable and opens/dismisses 21 modal dialog cases,
  checking after each one that the process is still alive.

</details>

<details>
<summary><b>Robustness: allocation and event failures stop the operation</b></summary>

This sweep does not change normal behaviour; it turns silent NULL or
`INVALID_HANDLE_VALUE` dereferences into a captured error and an orderly
failure.

* `src/Dialogs.c`: the `FileMRU` dialog snapshots its items before starting an
  icon job, submits the job to the shared worker pool and tolerates a failed
  submission; `WM_DESTROY` and the refresh path cancel and release the current
  job without waiting. `InfoBox` checks its 1 KiB message buffer.
* `src/Dlapi.c`: `DirList_*` entry points handle a missing property, the
  per-item `LV_ITEMDATA` / `DC_ITEMDATA` allocations and `IL_Create` free the
  PIDL and skip the item instead of writing through NULL, and the background
  icon job snapshots an `AddRef`'d shell folder plus cloned PIDLs so a list
  refresh cannot free data under the worker.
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

* `version.txt` at the repository root holds the build date in `YY.MM.DD` form.
  `resources/tools` turns it into `src/VersionRev.h` with numeric macros,
  `VERSION_DATE` and the git short hash; the file is generated and git-ignored.
  The version history lives in [changelog.txt](changelog.txt), not in this
  document.
* The version belongs to the build, not to a commit: `version.txt` is bumped
  when a newer build is made (normally when the date changes), and commits made
  on the same day share it. `changelog.txt` keeps one section per version,
  newest first, and its heading is exactly the value in `version.txt`.
* Each changelog line ends with the plain commit hash that introduced it; a
  comma-separated list means later commits refined it. GitHub renders the hashes
  as links. Older sections are only edited to fill in a missing hash.
* The About dialog shows the date version, a 32/64-bit label and the compiler
  (`MSVC 2026`); the commit hash is available in the generated header for
  diagnostics.
* The executable and the settings file are **lowercase** (`notepad2.exe`,
  `notepad2.ini`). The implicit configuration file name is derived from the
  executable base name, so a renamed build looks for its matching `.ini` next
  to the executable; `%APPDATA%` and `PATH` are not searched.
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

<details>
<summary><b>Threading: a bounded worker pool for background work</b></summary>

`src/Worker.c` / `src/Worker.h` provide the supported way to run work off the UI
thread:

* `WorkerPool_Create(n)` starts `n` threads with a FIFO job queue. A job is a
  plain function that receives a caller-owned context; the pool never touches
  the context, so the caller decides its lifetime.
* `WorkerPool_GetShared()` lazily starts the shared two-thread pool and
  `WorkerPool_ShutdownShared()` joins it before COM and the CRT shut down.
* `WorkerParallel_For(taskCount, task, context)` runs a data-parallel loop on a
  persistent team that is created lazily: the caller participates and up to
  `WORKER_PARALLEL_MAX_THREADS - 1` helpers (8 threads in total) share the
  tasks. Only one parallel job runs at a time behind a gate; each task index is
  reserved under the job lock, so a finished helper can never touch a later
  job's counter. `WorkerParallel_Shutdown()` joins the helpers before the CRT
  shuts down.
* Jobs never touch windows, GDI objects or Scintilla. They compute a result and
  `PostMessage` it to the owning window; the UI thread applies it and frees it.
* `WorkerPool_Wait` exists for tests and shutdown paths;
  `WorkerPool_Destroy` discards queued jobs and joins the threads.
* `src/ParallelIO.c` / `src/ParallelIO.h` implement the multipart file reader
  and writer. The reader maps the input read-only in chunks (falling back to a
  heap `ReadFile` buffer when mapping is unavailable) and converts UTF-16LE/BE,
  legacy codepages and UTF-8/raw copies in parallel. Chunk boundaries stay on
  UTF-8 code points, UTF-16 code units (including surrogate pairs) and DBCS
  lead bytes; stateful code pages (`CP_UTF7`, ISO-2022 and `MaxCharSize > 2`)
  use the serial whole-buffer path.
* The writer measures the exact output size, preallocates and truncates the
  file with `SetFilePointerEx`/`SetEndOfFile`, maps it `PAGE_READWRITE`, writes
  disjoint ranges in parallel (UTF-16LE/BE through `MultiByteToWideChar`, 8-bit
  through a wide intermediate) and flushes/unmaps before reporting success. A
  write-only or unmappable target falls back to serial positioned `WriteFile`
  calls. Lossy 8-bit saves are preflighted before the file is touched: without
  permission the file is left intact and `bDataLoss` is reported for the
  prompt; with permission the write uses `WC_NO_BEST_FIT_CHARS`.
* Both the synchronous (`EditReadFile` / `EditSavePrepare` + `EditSaveWrite`)
  and background load/save paths use this multipart I/O. `EditConvertText`, the
  encoding recode path, converts UTF-8 and the default ANSI codepage in
  parallel via `PIO_ConvertText`, with the same serial fallback for stateful
  code pages. Reloads and revert remain synchronous because their callers
  restore the caret, selection and scroll position or act on the text
  immediately; their read, decode and conversion still run in parallel.
* The recent-files dialog and the directory lists in Open With and Favorites
  are the first users: they snapshot their items on the UI thread, extract
  icons on the pool, and apply each result by index only while its job is still
  the current one. Cancelled or replaced jobs release their reference, and late
  results are ignored. The directory lists keep an `AddRef`'d shell folder and
  clones of the item PIDLs, so refilling or closing the list cannot free data
  while the worker reads it.
* Interactive opens (menu, recent files, favorites, drag and drop) read and
  decode the file on the pool: `EditReadFile` opens it, detects the encoding and
  converts the text, and `EditApplyFile` hands the result to Scintilla on the UI
  thread. The previous document stays visible and the editor is disabled until
  the result arrives, so it cannot be edited and then replaced; a new open
  cancels the running one, and `WM_DESTROY` joins it before the window goes
  away. Startup, reloads, change-notify and the single-instance handover stay
  synchronous because their callers act on the loaded text immediately.
  `FileLoadComplete` publishes the result for both paths.
* Interactive Save and Save As take the document snapshot on the UI thread
  (`EditSavePrepare`, after the line-ending and trailing-blank fix-ups) and
  convert and write it on the pool (`EditSaveWrite`). The document stays
  editable: every text change bumps a counter, and the completion only moves
  the save point and clears the modified marker when the counter is unchanged,
  so typing during the save is never marked as saved. A save cannot be
  cancelled, so the close prompt, autosave and the single-instance handover join
  a running save before they act; `WM_DESTROY` and `WM_ENDSESSION` join it as a
  last resort. `FileSaveComplete` publishes a successful save for both paths.
* Large Base64 selections (64 KiB and above) use the same pool: the UI thread
  snapshots the selection and change counter, the worker encodes or decodes it,
  and a posted completion applies the replacement only if the document and
  selection are still unchanged. The job is joined at window destruction or
  session end; smaller selections remain synchronous.
* `resources/tools/tests/worker-pool.c` proves parallel execution, a full drain,
  orderly shutdown, parallel-for task accounting over repeated jobs, zero-task
  calls and shutdown/restart; `parallel-io.c` verifies the mapped/chunked
  reader and writer, boundary handling, fallback writing, loss detection and
  parallel text conversion; `recent-files.c` opens and closes the dialog while
  icon jobs are still in flight, `async-open.c` switches documents through the
  recent list (including a file in a tree longer than `MAX_PATH`) and closes the
  window while a read may still be running, and `async-save.c` types into the
  real editor, saves, waits for the file to receive the text and for the
  modified marker to clear, then closes without a save prompt, once on a short
  path and once on a file in a tree longer than `MAX_PATH`.

</details>

<details>
<summary><b>Full main-menu coverage for existing commands</b></summary>

Every user-facing command that previously had only an accelerator is now
reachable from the main menu: `Select Word` and `Select Line`, `Find Next
Selection` and `Find Previous Selection`, `Goto Selection Start` and `Goto
Selection End`, `Increase Number` and `Decrease Number`, `Increase Long Line
Limit` and `Decrease Long Line Limit`, `Default Scheme`, `HTML Scheme` and
`XML Scheme`, `Toggle Excerpt` under Window Title Display, `Copy Pathname`,
`Copy Window Position` and `Default Window Position`. Selection-dependent
items follow the editor state, excerpt items stay available while an excerpt
is shown, and every entry has a Fluent icon mapping.

</details>

<details>
<summary><b>Settings menu entries for configuration-only options</b></summary>

Boolean options that previously required editing `notepad2.ini` are now
checkable entries under `Settings`: `Right-to-Left Editing` (`RTL`), `Simple
Indent Guides` (`SimpleIndentGuides`), `No HTML Guess` (`NoHTMLGuess`), `No CGI
Guess` (`NoCGIGuess`), `Ignore File Variables` (`NoFileVariables`) and `Add to
System Recent Documents` (`ShellUseSystemMRU`).

* Each entry reflects the loaded value and toggles the live option. The five
  `[Settings2]` options are written immediately; `RTL` follows the usual
  `[Settings]` flow and is saved by Save Settings Now or on exit.
* `Right-to-Left Editing` mirrors or unmirrors the editor immediately through
  `EditSetRTL`. The Ctrl+Shift shortcut remains a live layout switch and never
  rewrites the configured `RTL` value.
* Every entry has a Fluent icon mapping, and `menu-ini-settings` checks menu
  presence, check states, live effects and persistence across a restart.

</details>

<details>
<summary><b>Opt-in Fluent UI System Icons for menus</b></summary>

`Settings > Show Menu Icons` or `MenuIcons=1` in the `[Settings]` section adds
Fluent-style icons to every mapped main-menu entry, submenu entry and
context-menu entry. The option defaults to off and leaves the menu appearance
and toolbar exactly as before.

* `resources/icons/menu-icons.json` maps the menu commands to Fluent UI System
  Icons names and pins the upstream commit and regular style; the MIT-licensed
  generated asset is embedded as `IDR_MENUICONS` from
  `resources/icons/MenuIcons.bin`. `resources/tools/menu-icons.py` rebuilds the
  binary reproducibly; normal builds do not need Python or ImageMagick.
* `src/MenuIcons.c` parses the packbits-compressed masks, scales the nearest
  mask to the window DPI and renders 32bpp premultiplied DIB sections tinted
  from the current system menu colours. The glyph is semi-transparent with
  shifted shadow and highlight layers for a sunken look; checked and radio
  items get a composited badge because native menus hide check marks when an
  item bitmap is set. Disabled items keep their icon and Windows greys it.
* `WM_INITMENUPOPUP` applies the icons after `WM_INITMENU` has refreshed the
  checked, radio and enabled states, so fresh context and tray popups are
  covered without touching `IDR_POPUPMENU` lifecycle code. Bitmaps are cached
  by icon, size and state and reused; the cache is cleared on disable, theme or
  system colour change and on shutdown. Popup entries have no command ids in
  RC menu resources, so `MenuIcons.c` matches their labels to static ids.
* The `menu-icons` test loads the embedded resource from the built executable
  and checks the 32bpp masks, semi-transparency, highlight/shadow pixels,
  checked and radio composites, caching, theme refresh and disabling.

</details>

<details>
<summary><b>Opt-in scrolling for long menus</b></summary>

`Settings > Scroll Long Menus` or `ScrollMenus=1` in `[Settings]` makes long
native menus scrollable without changing short menus or the default look. It is
off by default.

* `src/MenuScroll.c` sets `MENUINFO.cyMax` when each popup opens. The cap is
  75% of the monitor work area, lowered to the space below the menu bar when
  the window is near the bottom of the screen, with a minimum usable height
  (scaled from 120 pixels at 96 DPI). Windows shows native scroll arrows only
  when the menu content exceeds the cap, and the usual menu placement keeps
  the popup inside the screen rather than cropping it.
* Submenus get the 75% cap; context and tray popups are initialized by
  `WM_INITMENUPOPUP` as well. The cap is recomputed on each open, so it follows
  monitor size or DPI changes, and disabling or shutdown clears it.
* While a popup is capped and has overflow, the mouse wheel scrolls it whenever
  the pointer is over the popup. Each wheel notch moves the number of items set
  by the Windows wheel-scrolling setting (`SPI_GETWHEELSCROLLLINES`, five items
  for page scrolling) using the native scroll arrows, and the wheel event is
  consumed while over the scrollable popup. When `ScrollMenus` is off the
  wheel is left to Windows.
* The `menu-scroll` test checks disabled, normal, low-window, submenu,
  disable and cleanup behaviour against the live monitor metrics;
  `menu-scroll-wheel` verifies item-step scrolling and restoration on an
  owner-drawn popup, and `menu-scroll-wheel-app` checks wheel scrolling of the
  real Settings menu with `ScrollMenus` on; with it off the menu stays uncapped
  (a natural menu taller than the work area may still scroll natively, while
  one that fits ignores the wheel).

</details>

<details>
<summary><b>Date-time formats: configurable short and long insert formats</b></summary>

`Settings > Date-Time Format...` opens a dialog with separate short and long
format fields, syntax hints and live previews. Empty fields use the locale
short/long date combined with the locale time without seconds, preserving the
old insertion behaviour. Both Windows picture-format syntax (`yyyy`, `MM`, `dd`,
`HH`, `mm`, ...) and legacy `%`/`strftime` specifiers are accepted, and the
result is formatted as time, a space and date.

* Custom formats are stored in `[Settings2] DateTimeShort` and
  `DateTimeLong`, and `Edit > Insert > Time/Date (Short Form)` /
  `(Long Form)` use them instead of the built-in locale strings.
* `src/Helpers.c` / `src/Helpers.h` provide the shared
  `GetDateTimeDefaultFormat()` and `FormatDateTime()` helpers used by both the
  dialog previews and the insert commands.
* `resources/tools/tests/datetime-format.c` covers locale defaults, custom
  picture formats loaded from the settings file, the dialog previews,
  validation, Save Settings Now and persistence across a restart.

</details>

<details>
<summary><b>Base64 encode and decode</b></summary>

`Edit > Special > Base64 Encode` and `Base64 Decode` (`Ctrl+Alt+B` /
`Ctrl+Alt+D`) transform the current selection as raw bytes, so arbitrary
encodings and embedded NUL bytes survive. The selection direction is preserved,
empty or rectangular selections are ignored, and invalid decode input reports
an error message.

* `src/Base64.c` / `src/Base64.h` implement the codec with static encoding and
  decoding lookup tables. The decoder accepts the standard and URL-safe
  alphabets, ignores space/tab/CR/LF, accepts missing padding, and rejects
  invalid characters, data after padding, excess padding and lone symbols.
* Small selections are transformed synchronously on the UI thread. Selections
  of 64 KiB or more are snapshotted and encoded/decoded on the shared worker
  pool; the result is posted back and applied only when the document change
  counter and selection/caret/anchor still match. A second Base64 command is
  ignored while a job is active, and the job is joined at window destruction or
  session end.
* `resources/tools/tests/base64-codec.c` covers the helpers and
  `resources/tools/tests/edit-base64.c` drives the real editor, including a
  70,000-byte background encode/decode round trip.

</details>

<details>
<summary><b>Right-to-left editing (opt-in)</b></summary>

`RTL=0` is the default; when enabled in `[Settings]`, the editor starts in
right-to-left layout and `Ctrl` + right `Shift` switches to RTL while
`Ctrl` + left `Shift` switches back to LTR. While the setting is off the
shortcuts do nothing. `Settings > Right-to-Left Editing` toggles `RTL` and
mirrors or unmirrors the editor immediately; Save Settings Now or exit writes
the new value to `[Settings]`.

* Only the editor area is mirrored: it uses `WS_EX_LAYOUTRTL` and the mirrored
  `SurfaceGDI`/device layout, moving the line-number margin to the right and
  the scrollbars to the left while the main window stays unmirrored.
* Hebrew and Arabic text, combining marks, line endings and encodings are
  preserved across layout switches. Selection ranges, caret movement and
  `Edit > Goto` continue to use document positions; the Goto dialog itself
  stays unmirrored.
* The long-line marker is visually mirrored to the left of its LTR position.
* Printing and page setup preserve the editor layout.
* The runtime shortcut only changes the live layout; it never rewrites the
  saved `RTL` setting, while the Settings menu entry updates both the live
  editor and the configured `RTL`. `Print.cpp` and the editor paths include the
  RTL handling.
* Typing, pasting or swapping Hebrew into a default ANSI document promotes it
  to UTF-8 rather than inserting `?` (see the Unicode input section below).
* Tests: `rtl-default-off`, `rtl-layout`, `rtl-persistence`, `rtl-print`,
  `rtl-scripts`, `rtl-toggle`, `rtl-marker-goto`, `hebrew-input`,
  `hebrew-insert` and `menu-ini-settings`.

</details>

<details>
<summary><b>Program-wide DPI scaling</b></summary>

`Settings > DPI Scaling...` adjusts the entire program scale as a percentage
from `50` to `300`, defaulting to `100` (the current level). The value is saved
as `DpiScale` in `[Settings2]`, clamped on load, and applied immediately after
changing it in the dialog.

* Scintilla, editor margins, themed dialog fonts, toolbar/rebar/status bar
  metrics and images, menu icons and scroll caps, status-pane widths, encoding
  icon strips and the font-dialog preview all follow the scale. At 100% the
  baseline layout is unchanged.
* `src/Helpers.c` / `src/Helpers.h` provide `GetDpiScale()`, `SetDpiScale()`
  and `ScaleDpi()`; `RefreshDpiScale()` in `src/Notepad2.c` recreates the bars
  and refreshes the editor and menus.
* `src/BitmapScale.c` / `src/BitmapScale.h` provide `BitmapScaleNearest()` for
  nearest-neighbour toolbar scaling. Source coordinates use floor scaling so
  the last output row and column stay inside the source bitmap at 300%.
* `resources/tools/tests/view-dpi-scale.c` covers dialog cancel/accept, invalid
  input, live margin/text scaling, persistence and restart, returning to 100%
  and startup clamping of out-of-range values; `bitmap-scale` checks the
  400x16-to-1200x48 pixel mapping, edge pixels, alpha and invalid input.

</details>

<details>
<summary><b>Command line: human-readable <code>--</code> options and copyable help</b></summary>

Every short switch has a case-insensitive long form accepted as `--name`,
`--name=value` or `--name value`; short switches still accept `/` or `-`.
Unknown `--` options are ignored rather than reinterpreted as short switches.

| Purpose | Short | Long |
| --- | --- | --- |
| Encoding | `/a`, `/unicode`, `/unicodebe`, `/utf8`, `/utf8sig` | `--ansi` (`--mbcs`), `--unicode` (`--utf16`), `--unicodebe` (`--utf16be`), `--utf8`, `--utf8sig` (`--utf8-signature`) |
| Line endings | `/crlf`, `/lf`, `/cr` | `--crlf` (`--cr+lf`), `--lf`, `--cr` |
| Encoding/goto | `/e NAME`, `/g LINE[,COL]` | `--encoding NAME`, `--goto LINE[,COL]` |
| Match text | `/m`, `/m-`, `/mr`, `/mb` | `--match`, `--match-last` (`--match-up`), `--match-regex`, `--match-backslash` (modifiers combine, e.g. `--match-regex-backslash-last`) |
| Instances | `/n`, `/ns`, `/r`, `/rs` | `--new` (`--new-instance`), `--new-single`, `--reuse`, `--reuse-single` |
| Position/title | `/p ...`, `/t TEXT` | `--position ...`, `--position-default`, `--position-left`, `--position-right`, `--title TEXT` |
| Editing/behaviour | `/l`, `/q`, `/s NAME`, `/d`, `/h`, `/x` | `--auto-reload`/`--no-auto-reload`, `--quiet`, `--scheme NAME`, `--default`, `--html`, `--xml` |
| Clipboard/window | `/c`, `/b`, `/i`, `/o` | `--clipboard`, `--pasteboard`, `--tray`, `--always-on-top` (`--on-top`)/`--no-always-on-top` |
| Settings/elevation | `/f FILE`, `/f0`, `/u` | `--ini FILE`, `--no-ini`, `--elevated` (`--admin`) |
| Shell/files/help | `/appid=ID`, `/sysmru=1`, `+`, `-`, `/z`, `/?` | `--appid=ID` or `--appid ID`, `--sysmru=1`, `--multi-file`, `--single-file`, `--skip-next` (`--notepad-replacement`), `--help` |

`? > Command Line Help` and `--help` open a themed **read-only multiline text
box** with the full reference and a **Copy** button; the text can also be
selected and copied directly. The dialog has a fixed monospace font and scrolls
horizontally and vertically when needed.

</details>

<details>
<summary><b>Fork credits and the <code>o</code> easter egg</b></summary>

The About dialog names **Elad Karako** and shows the repository link
<https://github.com/eladkarako/notepad2-mod> below the name; the command-line
help also includes the fork credit. Clicking the letter `o` in the author name
opens a simple **Snake** game: move with the arrow keys or `WASD`, eat the red
food, avoid the walls and your own tail, and watch the score grow. `Space` or
`Enter` restarts after a game over or win, and `Escape` or Close exits.
Clicking any other letter does nothing.

* `src/Version.h` holds the fork author and repository constants, and the About
  and game dialog resources are in `src/Notepad2.rc` (`IDD_GAME`).
* `resources/tools/tests/about-credits.c` checks the author name, repository
  link, non-`o` click, `o` click opening the Snake dialog, the starting score,
  keyboard input, closing the game and the About dialog remaining open.

</details>

<details>
<summary><b>Unicode input and insertion on default ANSI documents</b></summary>

Reproduction before the fix: set `DefaultEncoding=0` (the system ANSI default,
so new/untitled and signature-less files use Scintilla code page `0`, mapped to
Windows-1252 for input conversion) with either `RTL=0` or `RTL=1`; then type or
paste Hebrew into the document, insert a short/long date on a Hebrew locale, or
insert a Hebrew file name/path. Every unrepresentable character became `?`, so
an inserted Hebrew date or file name appeared as `?????`. ANSI documents remain
ANSI for representable input and keep their existing save behavior.

* Root cause: Scintilla's wide input paths (`AddWString`, inline IME,
  `EncodeWString` for Paste/OLE Drop) converted Unicode to the document code
  page with lossy `WideCharToMultiByte`, while Notepad2's date-time and
  filename insertion converted through `CP_ACP`/`CP_UTF8`. Scintilla's
  `SCI_SETCODEPAGE` only accepts `0`, UTF-8 or DBCS code pages, so an SBCS code
  page such as 1255 cannot simply be selected.
* Scintilla local patch: notification `SCN_NEEDENCODING` (2033) was added to
  `Scintilla.iface` and the generated headers. Before converting wide input,
  `EnsureEncodingForInput` runs a round-trip `CanEncodeWString` check and sends
  `SCN_NEEDENCODING` synchronously when the document code page cannot represent
  the text; insertion is suppressed if it is still unrepresentable afterward.
  `Paste` and `Drop` copy the wide clipboard/OLE text before releasing the data
  so promotion can happen safely inside `EncodeWString`.
* Host response: `MsgNotify` handles `SCN_NEEDENCODING` with
  `EditPromoteToUTF8`, which recodes the document through `PIO_ConvertText`,
  preserving the anchor/caret, first visible line, horizontal scroll and save
  point, and switches `iEncoding` to UTF-8 plus toolbar/status/title refresh.
  Empty documents only switch code page; read-only documents are refused.
  `EditReplaceSelectionWide` inserts date-time and filename/pathname text with
  the same promotion, and swap uses `EditGetClipboardTextWide`;
  `EditSciCodePage` maps code page `0` to 1252 to match Scintilla.
* Tests: `hebrew-input` (typing, paste, untitled, swap, RTL on/off, save),
  `hebrew-insert` (Hebrew date-time and filename/pathname insertion) and the
  updated `datetime-format` expectations.

</details>

<details>
<summary><b>Windows Unicode API audit</b></summary>

Remaining avoidable ANSI Win32 calls in the editor and Scintilla Windows
layers were replaced with wide or explicit UTF-8 conversions:
`SystemParametersInfoA` -> `SystemParametersInfoW`, `OutputDebugStringA` ->
`OutputDebugStringW`, `MessageBoxA` -> `MessageBoxW`,
`GetLocaleInfoA` -> `GetLocaleInfoW` and `AppendMenuA` -> `AppendMenuW`.
The remaining `A` imports are intentional UTF-8/ANSI document-buffer,
clipboard, command-line or vendored/mimalloc paths and are documented by the
`check` allow-list.

</details>

---

## Repository layout

```
Notepad2-mod/
  build/Notepad2.sln          solution (VS2026, v145)
  src/                        application sources (C, plus two C++ units)
    PathHelper.c/.h           long-path wrappers
    Base64.c/.h               byte-oriented Base64 codec
    BitmapScale.c/.h          nearest-neighbour bitmap scaling
    Error.c/.h                thread-local error chain
    Worker.c/.h               bounded worker pool and parallel team
    ParallelIO.c/.h           multipart mapped reader/writer and text conversion
    ScintillaBridge.cpp       registers the bundled AutoHotkey lexer
    Notepad2.rc               resources, version info, manifest reference
  scintilla/                  Scintilla 5.7.0 core  -> Scintilla.lib
  lexilla/                    Lexilla 5.6.0        -> Lexilla.lib
  resources/                  icons, manifest, config, tools, skills
  tests are in resources/tools/tests
  bin/                        build output (ignored by git)
  version.txt                 date version (YY.MM.DD)
  LICENSE                     MIT license
  changelog.txt               change history of this fork and of upstream Notepad2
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

Outputs: `bin\x86\Release\notepad2.exe`, `bin\x64\Release\notepad2.exe`
(optimized for newer x64 CPUs with AVX-512), `bin\ARM64\Release\notepad2.exe`
(and the Debug equivalents), plus the portable x64 baseline at
`bin\x64\ReleaseBaseline\notepad2_baseline.exe`
(`node resources\tools\tools.js build x64 releasebaseline`). The Release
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
pass/fail. The suite holds **113 test programs** (52 unit tests and 61
integration tests; the full table is in
[resources/tools/tests/readme.md](resources/tools/tests/readme.md)). Sources
listed on a `// uses:` line are compiled alongside the test from `src/`.
Integration tests receive `NP2_TEST_EXE` (the built x64 executable) and return
exit code `77` to skip when the application has not been built.

Selected rows are listed below; the test folder readme documents every program.

| Test | Covers |
| --- | --- |
| `path-helper-strings` | Append, remove file spec, rename/add extension, extended-path conversion both ways, canonicalization, environment expansion, long-path quoting |
| `path-helper-files` | Creating, writing, finding and deleting a directory tree and file beyond `MAX_PATH` (~386 characters) |
| `path-helper-process` | Copies the test program beyond `MAX_PATH` and launches it with `PathCreateProcessLong`, checking the child's exit code |
| `path-helper-shell` | `PathShellExecuteEx` launches a deep executable through the fallback while a short path still goes through the shell |
| `ini-file` | Settings engine beyond `MAX_PATH`: round trip, defaults, quotes, key deletion, section replace/clear, UTF-16 LE BOM/CRLF, and equivalence with the profile API on the reference configuration |
| `dialog-lifecycle` | 21 modal dialogs opened and dismissed against the real executable; regression test for the stack overflow |
| `error-chain` | Error capture, code retrieval, context ordering, unknown codes, truncation, clearing, thread isolation |
| `error-dialog` | Message box for an uncreatable file: names the file, appends the cause, process survives dismissal |
| `worker-pool` | Two blocking jobs run on two different threads, `WorkerPool_Wait` drains the queue, 100 counting jobs complete, shutdown joins the threads; parallel-for runs every task once across repeated jobs, handles zero tasks and restarts after shutdown |
| `parallel-io` | Multipart mapped reader and writer: empty/missing files, chunked conversion of UTF-16LE/BE, CP1252, CP932, GB18030 and UTF-7, code-point/surrogate/DBCS boundaries, BOM and truncation, write-only fallback, lossy 8-bit preflight and retry, and parallel text conversion |
| `recent-files` | The recent-files dialog is opened and closed repeatedly while its icon jobs are in flight; the process stays alive |
| `async-open` | Switches documents through the recent-files dialog, including one in a tree longer than `MAX_PATH`, and closes the window while a read may still be running; the MRU is seeded by earlier runs and the settings file is exercised |
| `async-save` | Types into the real editor, saves on the pool, checks that the file received the text and the modified marker cleared, and closes without a prompt; runs once on a short path and once beyond `MAX_PATH` |
| `log-file` | Opens a file whose first line is `.LOG`, checks that the appended date marks it modified, saves and checks the file grew, and closes cleanly |
| `ini-discovery` | A renamed executable creates and saves its matching `.ini` from the embedded defaults; a stale `notepad2.ini` on `PATH` is ignored for the implicit settings file |
| `menu-icons` | Loads the embedded menu icon resource from the built executable, checks semi-transparent sunken 32bpp bitmaps for normal, checked, radio, disabled and submenu entries, caching, theming and disabling |
| `menu-scroll` | Checks the opt-in menu height cap: off by default, 75% of the monitor work area, tighter near the bottom of the screen with a minimum height, submenu cap, disable and cleanup |
| `menu-ini-settings` | Settings menu check states, live RTL/indentation-guide changes and persistence for configuration-only toggles |
| `menu-scroll-wheel`, `menu-scroll-wheel-app` | Mouse-wheel scrolling of a capped owner-drawn menu and of the real Settings menu with `ScrollMenus` enabled; with it disabled the menu stays uncapped and menus that fit ignore the wheel |
| `datetime-format` | Date-time insert formats, the Date-Time Format dialog previews/validation, saving and persistence across restart |
| `hebrew-input`, `hebrew-insert` | Hebrew typing/paste/untitled/swap on default ANSI documents with RTL on and off, UTF-8 promotion and save, and Hebrew date-time/filename/path insertion |
| `base64-codec` | Base64 encode/decode helpers: alphabets, whitespace, padding, invalid input and embedded NUL bytes |
| `bitmap-scale` | Nearest-neighbour bitmap scaling: 400x16-to-1200x48 pixel mapping, bounded last row/column, alpha preservation and invalid input |
| `edit-base64` | Base64 commands in the real editor, selection direction, errors and large-selection worker offload |
| `view-dpi-scale` | DPI Scaling dialog range validation, live scaling, persistence, restart and clamping |
| `about-credits` | About fork credits, repository link and the Snake game click/keyboard flow |
| `rtl-default-off`, `rtl-layout`, `rtl-marker-goto`, `rtl-persistence`, `rtl-print`, `rtl-scripts`, `rtl-toggle` | RTL opt-in, shortcuts, mirrored layout/marker, selection/Goto, persistence, printing and Hebrew/Arabic script preservation |
| `edit-sort-dialog`, `edit-modify-lines-dialog`, `edit-enclose-dialog` | Modal line-tool dialogs: options, validation, selection handling and cancel |
| `view-zoom`, `view-wordwrap`, `view-display-toggles`, `view-toolbar-status`, `view-alwaysontop`, `view-mark-occurrences`, `view-tabsasspaces` | View commands, toggles, dialog settings, startup AlwaysOnTop, occurrence marks and tabs-as-spaces |
| `title-display`, `cmd-goto-line`, `cmd-match-text`, `cmd-encoding-eol`, `file-revert`, `settings-save-load` | Window title modes, Goto validation/landing, command-line match/goto, encoding/EOL flags, revert and settings persistence |

## Configuration and portability

* Drop `notepad2.exe` anywhere; the implicit settings file is `notepad2.ini` in
  the same directory and follows the executable name. `%APPDATA%` and `PATH`
  are not searched, so an unrelated copy there cannot change the configuration;
  `-f <file>` selects another settings file explicitly. Nothing is written to
  the registry during normal use; the optional Notepad-replacement toggle is
  the only feature that stores a value there, and only when chosen.
* A missing implicit settings file is created from the embedded minimal
  configuration (`resources/config/minimal/notepad2.ini`) on first run, so
  saving settings, single-instance reuse, a tab width of 4, long-line marking
  at column 80 and the standard toolbar start from a known state. The file is
  named after the executable, so renaming the build creates a matching `.ini`
  instead of reusing another copy. An explicit `-f` file that does not exist
  is created by "Save Settings Now" (F7).
* `resources/config/full/notepad2.ini` is the fully commented reference listing
  every option; it is not required at runtime.
* Builds are portable by design: static CRT, no COM registration, no installer,
  no background services. Optional shell integration (default Notepad
  replacement, jump lists, recent-documents MRU) is opt-in.

## Compatibility and limits

* The UI is intentionally unchanged: same theme, colours, fonts, icons, toolbar
  bitmaps, dialog layouts and menu structure as Notepad2-mod before this pass.
  The opt-in `MenuIcons=1` setting (Settings > Show Menu Icons) adds
  Fluent-style icons to menu entries, `ScrollMenus=1` (Settings > Scroll Long
  Menus) caps long menus so native scroll arrows appear only when needed,
  `RTL=0` keeps right-to-left editing off until enabled, and `DpiScale=100`
  keeps the baseline scale; all are off/neutral by default.
* `Edit > Special > Base64 Encode/Decode`, `Settings > Date-Time Format...` and
  `Settings > DPI Scaling...` are additive commands; the date-time insert
  formats default to the previous locale strings and DPI scaling defaults to
  the current 100% level.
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

## Credits

* [Florian Balmer](http://www.flos-freeware.ch) — original Notepad2
* [Kai Liu](http://code.kliu.org/misc/notepad2/) — patches that shaped this fork
* [RL Vision](http://www.rlvision.com/notepad2/about.asp) — Bookmark Edition
* [Elad Karako](https://github.com/eladkarako/notepad2-mod) — fork maintenance,
  modernization, RTL/DPI/Base64/date-time features and the 2026 changes
* Aleksandar Lekov, Bruno Barbieri and everyone else on
  [GitHub](https://github.com/XhmikosR/notepad2-mod/graphs/contributors)
* The Scintilla and Lexilla projects

## License and more information

* License: [LICENSE](LICENSE). MIT, Copyright (c) 2026 Elad Karako. The bundled
  Scintilla, Lexilla and mimalloc keep their own license files in their folders.
* Changelog: [changelog.txt](changelog.txt) — changes in this fork in dated
  sections, followed by the release notes of upstream Notepad2 4.2.25 and
  earlier, one line per change with the repository commit that introduced the
  line (`e5eb2fe` for the 4.1.24 import and all earlier notes). The manual of
  4.2.25 (features, keyboard shortcuts, regular expression syntax and
  command-line switches) is summarised in this README.
* Official Notepad2 site: <http://www.flos-freeware.ch/notepad2.html>
* Code folding guide: <https://github.com/XhmikosR/notepad2-mod/wiki/Code-Folding-Usage>
