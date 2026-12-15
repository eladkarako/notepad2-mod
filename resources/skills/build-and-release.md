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
| Stack reserve | 2 MB (`/STACK:2097152`) | Dialog re-entry used to overflow the 1 MB default. |

ARM64 does not take the x86 SSE option or large-address flag.

## Release profile (Cargo analogy)

The Release configuration is tuned like a Cargo release profile:

| Cargo `[profile.release]` | MSVC equivalent | Notes |
| --- | --- | --- |
| `codegen-units = 1`, `lto = true` | `/GL` + `/LTCG` | Whole-program optimization in all three projects, so cross-module calls in Scintilla and Lexilla are optimized together. |
| `opt-level = 3` | `/O2` (`MaxSpeed`) | Speed first, size second. |
| `debug = false`, `strip = true` | `GenerateDebugInformation=false`, `DebugInformationFormat=None` | No PDB, no COFF symbols in the shipped executable or static libs. |
| `incremental = false` | `LinkIncremental=false` (`/INCREMENTAL:NO`) | Release relinks from scratch for predictable output. |
| `panic = "abort"` | not applicable | C does not unwind; the C++ units still need `/EHsc` because Scintilla uses exceptions and must keep its current behaviour. |
| `rpath = false` | not applicable | PE imports have no runtime search path. |

`/OPT:REF` and `/OPT:ICF` stay on so the extra inlining from LTCG does not keep
unused code. Release builds are slower than Debug builds because of `/GL`;
that is expected.

## Allocator

`mimalloc/` vendors mimalloc 3.4.5 (MIT) with only `include/` and `src/`.
`mimalloc/NP2Mimalloc.c` compiles the single-source static override as C++,
defines `MI_MALLOC_OVERRIDE`, and is linked directly into `notepad2.exe`, so
`malloc`/`free`/`realloc`/`calloc`, the aligned and `_msize` entry points and
C++ `new`/`delete` use mimalloc. Keep the static CRT; do not turn this into a
DLL or an import library.

Only the Release configurations link the override. Debug keeps `/MTd` and the
debug CRT because `_malloc_dbg` / `_free_dbg` bookkeeping must stay paired;
mixing it with mimalloc hangs during CRT teardown. `NP2Mimalloc.c` uses
`#error` to reject an accidental debug-CRT build.
`resources/tools/tests/mimalloc-override.c` verifies with `mi_check_owned` that
the C entry points really return mimalloc memory.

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
