# Do and do not

A short, high-signal list. When in doubt, prefer the existing local pattern and
ask before making a sweeping change.

## Do

* Do keep the UI, icons, colours, fonts and keyboard behaviour stable unless a
  change is explicitly requested.
* Do use wide Win32 APIs (`...W`, or `...ExW` when an extended variant is
  needed). Prefer explicit `W` names in new code.
* Do use `src/PathHelper.h` (`MAX_PATH_LONG`, `Path*Long`, `PathToExtendedPath`)
  for any path that may exceed `MAX_PATH` instead of the legacy SHLWAPI
  `Path*` helpers.
* Do keep the app portable: local `.ini`, no registry, no installer, no system
  changes.
* Do link the static CRT (`/MT`) and keep the executable self-contained.
* Do build Release with `/LTCG /OPT:REF /OPT:ICF`, ASLR and DEP, and
  `/LARGEADDRESSAWARE` on x86.
* Do target Windows x86, x64 and arm64 only.
* Do make small, themed commits and build after each one. Do not push.
* Do run `resources/tools/bin/check.cmd` before committing.
* Do turn a repeatable check into a `resources/tools/tests/*.c` case run by
  `test.cmd`, not a scratch file in a temp directory.
* Do move long-running work off the UI thread when it is safe and measurable.
* Do free every handle, GDI object and allocation on every path.
* Do read a file before editing it; preserve UTF-16 resources and existing
  header comments.

## Do not

* Do not add `...A` ANSI API calls, `CP_ACP` conversions, or new
  `WCHAR x[MAX_PATH]` path buffers.
* Do not introduce an installer, signing step, zip packaging, or any build
  output other than the executables.
* Do not write to the registry or register shell integration at startup.
* Do not add npm dependencies; implement small helpers in `resources/tools/lib`.
* Do not reformat unrelated code or "clean up" files you are not changing.
* Do not edit third-party Scintilla code without documenting the patch; prefer
  upstream files during upgrades.
* Do not hard-code machine-specific paths or user names.
* Do not block the UI thread, busy-wait, or call `TerminateThread`.
* Do not commit `bin/`, `src/VersionRev.h`, or IDE user files.
* Do not change the theme/colours as a side effect of an engine upgrade.
* Do not silence warnings by disabling them globally.
* Do not delete files you do not understand; investigate first.

## Quick reference — project facts

| Thing | Value |
| --- | --- |
| Toolset | Visual Studio 2026 / `v145` |
| Architectures | x86 (`Win32`), `x64`, `ARM64`; x64 `Release` is AVX-512 optimized and `ReleaseBaseline` is the portable x64 build |
| Runtime | static CRT (`/MT`) |
| Config | `resources/config/notepad2.ini` |
| Settings | `RTL=0`, `DpiScale=100`, empty `DateTimeShort`/`DateTimeLong` defaults |
| Manifest | `resources/manifest/app.manifest` |
| Icons | `resources/icons/` |
| Tooling | `resources/tools/` (`bin/*.cmd`, `lib/*.js`) |
| Version file | `version.txt` (YY.MM.DD, tracked) |
| Generated version | `src/VersionRev.h` (ignored) |
| Executable | `notepad2.exe` (x64 Release optimized); `notepad2_baseline.exe` (ReleaseBaseline) |
| Config file | `notepad2.ini` (matches the executable name) |
| Solution | `build/Notepad2.sln` |
