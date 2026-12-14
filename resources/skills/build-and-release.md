# Build and release

## Toolchain

* Visual Studio 2026, C++ toolset `v145` (MSVC 14.5x).
* Windows SDK installed with the Desktop C++ workload.
* Node.js is required for `resources/tools` (versioning, build orchestration,
  checks). It is not a runtime dependency of the application.

## Build entry points

Use the wrappers under `resources/tools/bin/`:

```bat
build-all.cmd        :: x86 + x64 + arm64, Release
build-x64.cmd        :: x64 Release
build.cmd x64 debug  :: x64 Debug
clean.cmd all        :: clean everything
version.cmd          :: regenerate src\VersionRev.h
check.cmd            :: static scan
```

The solution lives at `build/Notepad2.sln` and the projects at
`src/Notepad2.vcxproj` and `scintilla/Scintilla.vcxproj`.

## Required build properties (Release)

| Setting | Value | Why |
| --- | --- | --- |
| Runtime library | `MultiThreaded` (`/MT`) | Static, dependency-free executable. |
| Whole program optimization | on (`/GL` + `/LTCG`) | Speed and size. |
| Optimization | `MaxSpeed` (`/O2`) | Speed. |
| Function/data folding | `/OPT:REF /OPT:ICF` | Remove unused and duplicate code. |
| Debug info | off (`/DEBUG:NONE`) | Lean release binaries. |
| ASLR | `/DYNAMICBASE` | Hardening. |
| DEP | `/NXCOMPAT` | Hardening. |
| Large address aware (x86) | `/LARGEADDRESSAWARE` | Use more than 2 GB on 64-bit Windows. |
| Enhanced instruction set (x86) | SSE2 | Baseline for all supported x86 CPUs. |
| Manifest | static, embedded via `.rc` | DPI + long path support. |

ARM64 does not take the x86 SSE option or large-address flag.

## Architecture notes

* `Win32` is MSBuild's name for x86.
* `x64` and `ARM64` are the other platform names.
* Cross-compilation uses `vcvarsall.bat amd64_arm64` on an x64 host; the tooling
  computes the correct host/target pair automatically.

## Versioning

The version is date based. `version.txt` at the repository root holds the
release date in `YY.MM.DD` form (for example `26.12.15`). The `version` task (run
by the build) writes the numeric macros to `src/VersionRev.h`, which is
git-ignored. Update `version.txt` to bump the version; `Version.h` falls back to
`0.0.0` if the generated header is absent.

## What we do not ship

Signing, zip archives and the Inno Setup installer were removed. Do not add
them back; releases are the built executables.
