# resources/tools/tests

Small, self-contained C programs that exercise the project's helper code. They
are compiled with the same Visual Studio toolset and C runtime flags as the real
build, then run, so a passing test means the helper really works on this machine.

Run them with:

```bat
bin\test.cmd                     :: compile and run every test
bin\test.cmd path-helper-files   :: run a single test by name
node tools.js test
```

## Writing a test

* Add a `<name>.c` file to this folder. It must provide `wmain()` (the runner
  links with `UNICODE`, so it is a wide entry point) and return `0` on success.
* If the test needs extra project sources, list them in a leading comment:

  ```c
  // uses: PathHelper.c
  ```

  Each name is resolved under `src/` and compiled alongside the test. Comma
  separate multiple files on one `uses:` line.
* The compiler is invoked with `/W4 /WX /MT /DUNICODE /D_UNICODE`, so warnings
  are errors and the static CRT is used, matching the shipped executable.
* Print via `wprintf`. Object files and the `.exe` are written to
  `bin/tests/<name>.exe` (git-ignored); the source of truth stays in this
  folder.

## Current tests

| Test | Covers |
| --- | --- |
| `path-helper-strings` | `PathAppendLong`, `PathRemoveFileSpecLong`, `PathRenameExtensionLong`, `PathToExtendedPath`/`FromExtendedPath`, `PathCanonicalizeLong`, `PathExpandEnvironmentStrings`. |
| `path-helper-files` | Creating and deleting a directory tree and file beyond `MAX_PATH`, plus `PathCreateFile`, `PathGetFileAttributes`, `PathFileExistsLong`, `PathFindFirstFile`, `PathSetFileAttributes`. |
