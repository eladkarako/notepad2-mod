# mimalloc

Vendored copy of [mimalloc](https://github.com/microsoft/mimalloc) **3.4.5**
(MIT, see `LICENSE`), used as a static allocator override in Release builds.

## Contents

* `include/`, `src/` — upstream files, unchanged.
* `NP2Mimalloc.c` — the only local file. It includes `src/static.c` in one C++
  translation unit with `MI_MALLOC_OVERRIDE`, suppresses third-party warnings
  and rejects a debug-CRT build.
* `upstream-readme.md` — upstream readme copied for reference. Its build
  instructions are not used.

Only `NP2Mimalloc.c` is listed in `src/Notepad2.vcxproj`, and only for the
Release configurations. Debug keeps `/MTd` and the debug CRT.

## Updating

1. Download the desired tag and replace `include/` and `src/` wholesale.
2. Copy the upstream `LICENSE` and `readme.md` (as `upstream-readme.md`).
3. Update the version in the root `README.md`.
4. Build all six configurations and run `node resources\tools\tools.js test`.
