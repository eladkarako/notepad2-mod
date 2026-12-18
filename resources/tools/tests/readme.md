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
* Return `77` to skip a test that cannot run here. The runner treats skipped
  tests as neither passed nor failed.

## Integration tests

Tests that drive the real application are ordinary test programs; they just
launch `notepad2.exe` and talk to it through Win32 messages. The runner exports
`NP2_TEST_EXE` with the built x64 executable
(`bin/x64/Release`, then `bin/x64/Debug`), so a test can start the application
without hard-coding a path. Build the application first; otherwise the test
reports `SKIP`.

## Current tests

| Test | Covers |
| --- | --- |
| `path-helper-strings` | `PathAppendLong`, `PathRemoveFileSpecLong`, `PathRenameExtensionLong`, `PathToExtendedPath`/`FromExtendedPath`, `PathCanonicalizeLong`, `PathExpandEnvironmentStrings`, `PathQuoteSpacesLong`/`PathUnquoteSpacesLong` (including beyond `MAX_PATH`). |
| `path-helper-files` | Creating and deleting a directory tree and file beyond `MAX_PATH`, plus `PathCreateFile`, `PathGetFileAttributes`, `PathFileExistsLong`, `PathFindFirstFile`, `PathSetFileAttributes`. |
| `path-helper-search` | `PathSearchFileLong`: fully qualified names are only checked, relative names are found next to the executable, in the current directory and on `PATH` (beyond `MAX_PATH`), in that order. |
| `path-helper-process` | `PathCreateProcessLong` and `PathIsDirectoryLong`: a copy of the test program placed beyond `MAX_PATH` is launched and its exit code checked. |
| `path-helper-shell` | `PathShellExecuteEx`: a deep executable runs through the CreateProcess fallback while a short path still goes through `ShellExecuteEx`. |
| `ini-file` | `IniFile_*`: round trip, defaults, quotes, case-insensitive names, key deletion, section replace/clear, UTF-16 LE BOM with CRLF, a file beyond `MAX_PATH`, and equivalence with `GetPrivateProfileString`/`GetPrivateProfileSection` on `resources/config/full/notepad2.ini`. |
| `manifest-long-path` | Reads the embedded `RT_MANIFEST` and checks `longPathAware`, per-monitor DPI awareness, `asInvoker` and the Windows 10/11 compatibility entry. |
| `long-path-open` | Opens a file in a directory tree beyond `MAX_PATH` through the real application, checks that it loads and closes cleanly, and removes the tree afterwards. |
| `mimalloc-override` | Compiles the static override and checks that `malloc`, `calloc`, `realloc`, `_msize` and `_aligned_malloc` are served by mimalloc. |
| `dialog-lifecycle` | Opens and dismisses modal dialogs (About, Run, favorites, encoding, line tools, ...) and checks the process survives. Regression test for the stack overflow that closed the application when a dialog was dismissed. |
| `error-chain` | Error chain helper: capture, code retrieval, context order, unknown Win32 codes, truncation, clearing and thread isolation. |
| `error-dialog` | Launches the application with a file that cannot be created and checks the message box names the file, appends the captured cause and survives dismissal. |
| `embedded-config` | Starts the application with an explicit `-f` settings file that does not exist, triggers "Save Settings Now" and checks the file it creates is seeded from the embedded default configuration (BOM, `[notepad2]`, `[Settings]`, `ShellAppUserModelID`, MRU sections). |
| `ini-discovery` | A renamed executable creates and saves its matching `.ini` from the embedded defaults on first run; a stale `notepad2.ini` on `PATH` is never used for the implicit settings file. |
| `worker-pool` | `WorkerPool_Create`, `WorkerPool_Submit`, `WorkerPool_Wait` and `WorkerPool_Destroy`: two blocking jobs run on two threads, 100 queued jobs all complete, and shutdown joins the threads; `WorkerParallel_For` runs every task once across repeated jobs, ignores zero tasks and restarts after `WorkerParallel_Shutdown`. |
| `parallel-io` | `PIOInput_*`, `PIO_CopyText`/`PIO_Utf16ToUtf8`/`PIO_CodepageToUtf8`/`PIO_ConvertText` and `PIO_WriteRaw`/`PIO_WriteUtf16`/`PIO_WriteCodepage`: empty and missing files, UTF-16LE/BE with BOM and split surrogate pairs, odd trailing bytes, CP1252, CP932 DBCS and GB18030 boundaries, UTF-7 serial paths, mapped writing with truncation, write-only fallback, lossy 8-bit preflight and retry, and parallel UTF-8/CP1252/CP932 recode. |
| `recent-files` | Opens and dismisses the recent-files dialog eight times against the real executable while the icon jobs may still be running; half the runs close immediately, half wait for the icons. |
| `async-open` | Three runs against the real executable: two store `first.txt` and a file in a tree longer than `MAX_PATH` in the recent list, the third loads `second.txt` at startup, switches to both stored files through the recent-files dialog, and then closes the window immediately after requesting the deep file again. |
| `async-save` | Types into the real editor, sends the Save command, waits for the file to receive the text and for the modified marker to clear, then closes the window and expects a clean exit without a save prompt; runs once on a short path and once on a file in a tree longer than `MAX_PATH`. |
| `log-file` | Opens a file that begins with `.LOG`, waits for the appended date to mark the document modified, saves and checks the file grew, then closes without a save prompt. |
| `menu-icons` | Loads the embedded `IDR_MENUICONS` resource from the built executable, verifies normal, checked, radio, disabled and submenu entries get semi-transparent sunken 32bpp bitmaps, that cached bitmaps are reused, and that disabling, theming and cleanup restore a clean menu. |
| `menu-scroll` | Verifies the opt-in `MENUINFO` max-height cap: no cap while disabled, 75% of the monitor work area normally, a tighter cap with a minimum usable height when the window is near the bottom, submenu handling, and clearing on disable or cleanup. |
