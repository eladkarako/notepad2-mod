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
build-x64.cmd        :: x64 Release (AVX-512, notepad2.exe)
build.cmd x64 baseline :: x64 ReleaseBaseline (portable x64, notepad2_baseline.exe)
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
| Optimized x64 Release | `/arch:AVX512` + `/Gw` | Faster code for newer x64 CPUs; use `ReleaseBaseline` for portable x64. |
| Manifest | static, embedded via `.rc` | DPI + long path support. |
| Stack reserve | 2 MB (`/STACK:2097152`) | Dialog re-entry used to overflow the 1 MB default. |

ARM64 does not take the x86 SSE option or large-address flag.

### Optimized x64 Release and portable ReleaseBaseline

x64 `Release` (`bin\x64\Release\notepad2.exe`) is the optimized build for newer
x64 CPUs: it adds `/arch:AVX512` and `/Gw` to the baseline Release flags. It
uses the same `/GL` + `/LTCG`, `/O2` speed optimization, `/MT` static CRT,
`/OPT:REF`, `/OPT:ICF`, `/DEBUG:NONE`, `/DYNAMICBASE`, `/NXCOMPAT` and
large-address-aware PE characteristics as the other Release builds.

`ReleaseBaseline|x64` is the x64-only portable configuration with the baseline
x64 instruction set (no AVX-512). It uses the same Release profile and writes
`bin\x64\ReleaseBaseline\notepad2_baseline.exe`. The x86 and ARM64 Release
configurations also remain portable baseline builds. Build the portable x64
variant with `build.cmd x64 baseline` or
`node tools.js build x64 releasebaseline`; the tooling accepts `baseline`,
`release-baseline` and `releasebaseline` and rejects non-x64 architectures for
`ReleaseBaseline`.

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

The version is date based and belongs to the build, not to a commit. The
`version` task (run by the build) reads `version.txt` and the git short hash and
writes `src/VersionRev.h` (git-ignored); `Version.h` falls back to `0.0.0` when
the generated header is absent.

Rules:

* `version.txt` holds `YY.MM.DD`, the date of the current build. Bump it when a
  newer build is produced, normally when the calendar date advances, and in the
  same change that starts the new changelog section. Do not bump it per feature
  commit; several commits made on the same day share the version.
* `changelog.txt` keeps one section per version, newest first. The heading is
  exactly the value in `version.txt`; new work is appended to the top section.
  When the build date changes, add a new top section and bump `version.txt` in
  the same commit. Never rewrite an older section, except to fill in a missing
  commit hash.
* Every line, in the fork sections and in the upstream history, ends with the
  plain commit hash that introduced it into this repository. Several hashes,
  comma separated, mean later commits refined the same line. Upstream lines
  before 4.1.24 carry `e5eb2fe`, the import commit that brought them in with the
  4.1.24 manual. Hashes are written without backticks: GitHub turns them into
  links automatically.
* The changelog entry for a commit is added after the commit exists, so the hash
  is real; the project pattern is a separate `changelog: ...` commit. This
  applies to the upstream history as much as to the fork sections.
* Update `README.md` (feature, threading and test tables) and the matching skill
  for the newest features in the same batch. Documentation is part of the
  change, not a follow-up.

## What we do not ship

Signing, zip archives and the Inno Setup installer were removed. Do not add
them back; releases are the built executables.
