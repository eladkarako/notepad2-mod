# resources/tools/tests

Small, self-contained C programs that exercise the project's helper code and
drive the real application. They are compiled with the same Visual Studio
toolset and C runtime flags as the real build, then run, so a passing test means
the code really works on this machine.

The folder holds **113 test programs**: 52 focused unit tests and 61
integration tests that launch the built `notepad2.exe` (or a copied child
process). The runner compiles and runs them sequentially, ignores `.h` helper
headers, accepts one test name as its only argument, and writes objects and
executables to `bin/tests/`.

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

Shared helpers live in `integration_test.h` (window and dialog lookup, editor
text access, command posting, waits and process cleanup). Tests that do not use
the shared header still find or copy the executable themselves and honour
`NP2_TEST_EXE`. The test runner and integration tests never leave the real
application running: close or discard untitled documents before exiting, and
wait for asynchronous load/save/title updates instead of sleeping.

## Current tests

| Test | Covers |
| --- | --- |
| `about-credits` | About dialog fork credits, repository link, non-`o` click ignored, clicking the `o` opens "Snake", starting score, keyboard input and clean close. |
| `async-open` | Three runs against the real executable: recent-list storage, loading `second.txt`, switching to short and beyond-`MAX_PATH` files through the recent-files dialog, and closing while a deep read may still be running. |
| `async-save` | Types into the real editor, sends Save, waits for the file text and cleared modified marker, then closes without a prompt; runs on a short path and beyond `MAX_PATH`. |
| `base64-codec` | `Base64_Encode`/`Base64_Decode`: standard and URL-safe alphabets, ignored whitespace, missing padding, invalid/post-padding/excess-padding/lone-symbol rejection, embedded NUL bytes and size helpers. |
| `bitmap-scale` | `BitmapScaleNearest`: 400x16 strip scaled to 1200x48 at 300%, every pixel mapping including the last row/column inside the source, alpha preservation and invalid input. |
| `cmd-encoding-eol` | Command-line encoding and EOL flags plus the matching Encoding and Line Endings menu commands on an untitled document. |
| `cmd-goto-line` | Edit > Goto: initial line, cancel, invalid line/column validation, line/column landing, empty column and column clamping. |
| `cmd-match-text` | Command-line `-m`, `-m-`, `-g`, `-g` + `-m`, `-mR` and `-mB` selection and caret behaviour. |
| `datetime-format` | Locale-default insertion, custom picture formats loaded from settings, the Date-Time Format dialog previews and validation, Save Settings Now and persistence across restart. |
| `dialog-lifecycle` | Opens and dismisses 21 modal dialog cases (About, Open With, Run, favorites, encoding, line tools, Date-Time Format, DPI Scaling, ...) and checks the process survives. Regression test for the stack-overflow dismissal crash. |
| `edit-base64` | Base64 Encode/Decode in the real editor: standard encoding, whitespace/URL-safe decode, embedded NUL output, selection direction, empty/rectangle selections, invalid-input message box and 70,000-byte background worker round trip. |
| `edit-bookmarks` | Toggles markers, walks bookmarks with wrap-around in both directions and clears all bookmarks. |
| `edit-brace-match` | Matching bracket navigation before/after the caret, selecting through the match in both directions, and unmatched positions left alone. |
| `edit-case` | Uppercase, lowercase, invert and sentence case on the current selection, plus empty-selection no-ops. |
| `edit-clipboard` | Copy, paste, copy all, cut, swap and clear against the real clipboard, checking selection and clipboard state. |
| `edit-comments` | Line and stream comment toggling in the C and Python lexers and unsupported commands in the default text lexer. |
| `edit-enclose-dialog` | Enclose Selection dialog wrapping, preserved selection, remembered values and cancel. |
| `edit-find-selection` | Find Next/Previous Selection with an existing selection and the word-at-caret fallback when no selection exists. |
| `edit-indent-tabs` | Tab width 4 indent/unindent and conversion between tabs and spaces, including leading-whitespace-only variants. |
| `edit-line-ops` | Duplicate/delete/copy/cut lines, moving lines, deleting to line start/end and joining selected lines. |
| `edit-modify-lines-dialog` | Prefix/append text, numbering macros, document line numbers, selection normalization and cancel. |
| `edit-number` | Increase/Decrease Number for zero-padded decimal, width growth, hexadecimal, selection adjustment and no-op cases. |
| `edit-selection` | Select all, word at caret (with whitespace fallback), current line and Goto Selection Start/End caret movement. |
| `edit-sort-dialog` | Sort dialog default/dependent controls, cancel, ascending/descending, case-insensitive and duplicate-handling modes with locale order and remembered options reset. |
| `edit-undo-redo` | Clears history, then verifies multiple edits undo and redo in order. |
| `edit-url-escape` | URL, C escape and hexadecimal conversion helpers, selection adjustment and preserved direction. |
| `edit-whitespace` | Trim trailing blanks, compress spaces, merge/remove blank lines, strip first/last character and pad lines to a common width. |
| `embedded-config` | Runs Save Settings Now against a missing `-f` file and checks the BOM, sections and embedded-only keys from the default configuration. |
| `error-chain` | Error chain capture, code retrieval, context order, unknown Win32 codes, truncation, clearing and thread isolation. |
| `error-dialog` | Launches the app with an uncreatable path and checks the message box names the file, appends the captured cause and survives dismissal. |
| `error-format` | Context frames, printf-style contexts, cause capture, punctuation, frame limits and buffer handling. |
| `error-thread` | Concurrent worker threads keep independent error chains; nothing leaks into the caller. |
| `error-truncate` | Exact buffer capacities around the trailing full stop, non-ASCII final characters, already-punctuated frames, repeated captures, format truncation and frame limits. |
| `file-copy-pathname` | Copy Pathname copies the untitled placeholder for a new document and the full file path for an opened file. |
| `file-revert` | Edits a file, changes it on disk and reverts: modified confirmation, cancel keeps edits, accept reloads disk text and restores selection, clean revert is prompt-free. |
| `hebrew-input` | Typing, pasting, untitled documents and selection swap on default ANSI files with RTL on and off: Hebrew text is preserved, the document is promoted to UTF-8, selection/caret and Encoding menu state follow, and saving writes UTF-8 without a signature. |
| `hebrew-insert` | Short/long date-time formats with Hebrew locale names and Hebrew filename/pathname insertion on default ANSI documents promote to UTF-8 instead of replacing characters with `?`, and save round-trips the Hebrew text. |
| `ini-discovery` | Renamed executable creates and saves its matching `.ini` from embedded defaults; a stale `notepad2.ini` on `PATH` is ignored. |
| `ini-file` | `IniFile_*` round trip, defaults, quotes, case-insensitive names, key deletion, section replace/clear, UTF-16 LE BOM with CRLF, beyond-`MAX_PATH` file and equivalence with `GetPrivateProfileString`/`GetPrivateProfileSection` on the reference configuration. |
| `ini-file-case` | Section/key names are case-insensitive, surrounding whitespace is ignored and updates preserve file spelling. |
| `ini-file-comments` | Comments, blank lines and key order are preserved; semicolons only start comments at line start. |
| `ini-file-defaults` | Default values, integer parsing and buffer limits. |
| `ini-file-delete` | Deleting keys/sections removes only requested text and succeeds without creating a file when nothing changes. |
| `ini-file-large` | Many lines forcing line-array growth, and an oversized file beyond the 32 MiB read limit. |
| `ini-file-malformed` | Missing brackets, empty names, keys without values, indented comments, key-like lines before sections, duplicate headers and whitespace. |
| `ini-file-missing` | Missing file reads as empty, writes create it, and a directory path is reported unusable. |
| `ini-file-quotes` | Quote handling matches the profile API: trim first, remove one surrounding pair on read, keep raw stored text. |
| `ini-file-sections` | Section enumeration and replacement with empty/missing sections, comment removal and small buffers. |
| `ini-file-set-edge` | Section creation on missing files, null section deletion, duplicate keys, spacing before `=`, values with `=`/`;`, empty values, LF-only input and comments in empty sections. |
| `ini-file-unicode` | Reads UTF-16 LE and UTF-8 BOM files, accepts LF-only input and writes UTF-16 LE with BOM and CRLF. |
| `log-file` | Opens a `.LOG` file, checks the appended date marks it modified, saves, checks the file grew and closes without a prompt. |
| `long-path-open` | Opens a file in a tree beyond `MAX_PATH` through the real app, checks it loads and closes cleanly, then removes the tree. |
| `manifest-long-path` | Reads the embedded `RT_MANIFEST` and checks `longPathAware`, per-monitor DPI awareness, `asInvoker` and the Windows 10/11 compatibility entry. |
| `menu-icons` | Loads the embedded `IDR_MENUICONS` resource from the built executable, verifies normal/checked/radio/disabled/submenu 32bpp bitmaps, caching, theming and disabling. |
| `menu-ini-settings` | Checkable Settings menu entries for RTL and the `[Settings2]` toggles: menu presence, check states, live editor effects, immediate key updates and persistence across restart. |
| `menu-main-commands` | Checks that the 17 previously accelerator-only commands are present in the main menu and that selection, number, excerpt and always-enabled entries follow editor state. |
| `menu-scroll` | Opt-in `MENUINFO` max-height cap: no cap while disabled, 75% of the work area normally, tighter low-window cap with minimum height, submenus and clearing on disable/cleanup. |
| `menu-scroll-owner` | `MenuScroll` NULL owner/menu arguments, disabling before apply, cleanup while disabled, deeply nested submenus and independent owner windows. |
| `menu-scroll-wheel` | Mouse wheel scrolls a capped owner-drawn popup down by the system wheel step and back to the top without changing selection. |
| `menu-scroll-wheel-app` | Opens the real Settings menu with `ScrollMenus` enabled and verifies wheel scrolling changes and restores the rendered menu; with `ScrollMenus` disabled the menu stays uncapped (a natural menu taller than the work area may still scroll natively, while a menu that fits ignores the wheel). |
| `mimalloc-override` | Compiles the static override and checks `malloc`, `calloc`, `realloc`, `_msize` and `_aligned_malloc` are served by mimalloc. |
| `parallel-io` | Multipart mapped reader/writer, chunked UTF-16/UTF-8/DBCS/codepage conversion across 1 MiB boundaries, mapped/fallback writers and lossy-codepage preflight. |
| `parallel-io-codepage-edges` | Codepage read conversion edge cases against reference conversions: single-byte, double-byte, UTF-8, stateful UTF-7, ACP aliases, zero padding and discarded outputs. |
| `parallel-io-codepage-write` | Multi-megabyte UTF-8 to CP932 parallel conversion across many chunks compared with one Win32 conversion. |
| `parallel-io-convert-errors` | `PIO_ConvertText`: same-code-page copies, ACP aliases, empty input, invalid code pages, unmappable replacement and NULL outputs. |
| `parallel-io-fallback` | Write-only handles use the fallback path; read-only handles fail and leave the file untouched. |
| `parallel-io-input-errors` | Missing/empty files, close behavior, NULL output pointers, empty conversions and invalid code pages. |
| `parallel-io-longpath` | `PIOInput_Open` maps a file beyond `MAX_PATH` in a deep tree, exposes its contents and reports a missing deep file as an open error. |
| `parallel-io-utf16-cases` | UTF-16 read/write around byte order, BOM handling, odd trailing bytes, empty input and discarded output pointers. |
| `parallel-io-utf16-roundtrip` | Large UTF-16 write/read round trips across chunk boundaries, including a surrogate pair, little/big endian with BOM and comparison with the source. |
| `parallel-io-write-edges` | Invalid handles, empty/prefix-only output, BOM toggles, lossy refusal with NULL flag and NULL error/output pointers. |
| `path-helper-append` | `PathAppendLong` joins components without duplicate separators and truncates safely when the buffer is too small. |
| `path-helper-bounds` | Exact capacity boundaries for append, remove file spec, rename extension and extended-path conversion. |
| `path-helper-canonicalize` | `PathCanonicalizeLong` resolves relative segments and separators beyond the classic `MAX_PATH` helper. |
| `path-helper-directory-tree` | `PathCreateDirectoryTree` creates every missing component including beyond `MAX_PATH` and succeeds when the tree exists. |
| `path-helper-expand` | `PathExpandEnvironmentStrings` resolves variables through a heap buffer and leaves unknown names intact. |
| `path-helper-extended` | `PathToExtendedPath`/`PathFromExtendedPath` for drive, UNC, relative and already-extended paths, including truncation. |
| `path-helper-files` | Creates/deletes a directory tree and file beyond `MAX_PATH`, plus `PathCreateFile`, `PathGetFileAttributes`, `PathFileExistsLong`, `PathFindFirstFile` and `PathSetFileAttributes`. |
| `path-helper-filespec` | `PathRemoveFileSpecLong` after trailing separators, forward slashes and long paths. |
| `path-helper-find-first` | `PathFindFirstFile`, `PathFileExistsLong`, `PathIsDirectoryLong` and attribute wrappers on ordinary and wildcard paths. |
| `path-helper-module` | `PathGetModuleFileName` returns the full test executable path, supports large buffers and truncates safely for tiny buffers. |
| `path-helper-process` | `PathCreateProcessLong`/`PathIsDirectoryLong`: a copy beyond `MAX_PATH` is launched and its exit code checked. |
| `path-helper-quote` | `PathQuoteSpacesLong`/`PathUnquoteSpacesLong` quote paths with spaces, preserve others and report overflow without corrupting the buffer. |
| `path-helper-rename` | `PathRenameExtensionLong` replaces only the last extension, adds a missing one and handles empty extensions/overflow. |
| `path-helper-search` | `PathSearchFileLong`: fully qualified names are only checked; relative names search next to the executable, current directory and `PATH` (beyond `MAX_PATH`) in that order. |
| `path-helper-shell` | `PathShellExecuteEx`: a deep executable runs through the CreateProcess fallback while a short path uses `ShellExecuteEx`. |
| `path-helper-strings` | `PathAppendLong`, `PathRemoveFileSpecLong`, `PathRenameExtensionLong`, `PathToExtendedPath`/`FromExtendedPath`, `PathCanonicalizeLong`, `PathExpandEnvironmentStrings` and long-path quoting (including beyond `MAX_PATH`). |
| `recent-files` | Opens and dismisses the recent-files dialog eight times while icon jobs may still be running; half close immediately, half wait for icons. |
| `rtl-default-off` | RTL is off by default; Ctrl+right/left Shift do nothing while off and only the editor is ever mirrored. |
| `rtl-layout` | Mirrored editor carries `WS_EX_LAYOUTRTL` and `LAYOUT_RTL`, line-number margin stays visible, main window is not mirrored, and toggling back restores LTR without losing the document. |
| `rtl-marker-goto` | Long-line marker is visually mirrored in RTL; selection and Goto use the same document positions, the Goto dialog stays unmirrored, and line/column landing/collapse work. |
| `rtl-persistence` | `RTL` loads from and saves to the settings file; live shortcut toggles do not rewrite the configured value. |
| `rtl-print` | Print/page setup does not disturb the editor layout (empty document avoids depending on a printer). |
| `rtl-scripts` | UTF-8 Hebrew/Arabic text with combining marks keeps document, encoding and line structure across RTL/LTR switches. |
| `rtl-toggle` | With RTL enabled, Ctrl+right Shift switches to RTL and Ctrl+left Shift back; both Ctrl keys work and the main window stays unmirrored. |
| `settings-save-load` | Changes view/editor settings, saves with Save Settings Now, checks the file, restarts and verifies restoration; `SaveSettings=0` leaves unrelated settings untouched on exit. |
| `title-display` | Four title modes (file name only, file name with path, full path, selection excerpt), Toggle Excerpt, read-only suffix and modified marker. |
| `view-alwaysontop` | Toggles topmost from Settings and checks saved `AlwaysOnTop` is applied on startup. |
| `view-display-toggles` | Whitespace, EOL, indentation guide, current line, numbering, selection margin and brace-matching toggles check Scintilla state and menu checks. |
| `view-dpi-scale` | DPI Scaling dialog range validation, live editor/margin scaling, saving, restart restoration, return to 100% and startup clamping of out-of-range values. |
| `view-lexer-scheme` | Default/HTML/XML scheme commands switch the Scintilla lexer while preserving document text. |
| `view-line-limit` | Increase/Decrease Long Line Limit enables the marker when off, advances and restores the edge column. |
| `view-mark-occurrences` | Indicator ranges for three occurrence colours, whole-word/case matching, off clearing marks and disabled dependent options. |
| `view-tabsasspaces` | Tabs as Spaces toggle and Tab Settings dialog initial values, cancel, invalid input, apply and reopen. |
| `view-toolbar-status` | Toggles toolbar rebar and status bar, checking visibility and menu check marks. |
| `view-window-position` | Copy Window Position writes the current `/pos` placement; Default Window Position moves the window from a placed location. |
| `view-wordwrap` | Word wrap toggle, Word Wrap Settings dialog mode/indent/indicators, editor application and remembered values on reopen. |
| `view-zoom` | Zoom In, Zoom Out and Reset Zoom update the Scintilla zoom level while the document stays intact. |
| `worker-destroy` | Worker pool lifecycle edge cases: NULL-safe APIs, create clamping, submit validation, and Destroy discarding queued jobs while a running job finishes. |
| `worker-parallel` | `WorkerParallel_For`: serialized concurrent callers, task counts, caller thread participation, NULL/zero calls and large task lists. |
| `worker-pool` | `WorkerPool_Create`/`Submit`/`Wait`/`Destroy`: two blocking jobs on two threads, 100 queued jobs, shutdown joins; parallel-for accounting across repeated jobs, zero tasks and shutdown/restart. |
| `worker-pool-order` | FIFO ordering, empty/repeated waits, submission after a wait, NULL-context jobs and shared-pool shutdown. |
| `worker-shared` | Shared worker pool returns the same instance, runs jobs and reports a parallel thread count in the documented range. |
