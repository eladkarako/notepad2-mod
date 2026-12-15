# Code style

Notepad2-mod is plain C with a few C++ translation units (Scintilla, printing).
Match the surrounding file rather than imposing a new style.

## Language level

* C code: C89/C99 that MSVC accepts. Avoid compiler-specific extensions unless
  already used in the file.
* C++ code (Scintilla, `Print.cpp`): keep it conservative and compatible with
  the toolset; do not introduce exceptions into code that assumes none.
* No C++ standard library in the application layer unless it is clearly worth
  the binary size. Prefer Win32 and small helpers.

## Naming

* Types: `PascalCase` (`struct EditFile`, `LPWSTR`).
* Functions: `PascalCase` with a module prefix where it helps (`FileLoad`,
  `SciCall_...`).
* Globals: `g_` prefix only if the file already uses it; otherwise follow the
  existing `sz`, `i`, `b`, `f` Hungarian-ish convention used in this codebase.
* Constants and macros: `UPPER_SNAKE_CASE`.
* Keep the existing `sz`, `cch`, `lp`, `h` prefixes in Win32-heavy code. Do not
  rename variables just for style.

## Formatting

* Indentation is two spaces in the application sources; Scintilla keeps its
  own tabs/spaces convention. Match the file.
* Braces on their own line for functions, same line is acceptable where the
  file does it.
* One statement per line.
* No tabs in new application code.
* No trailing whitespace. `check.cmd` flags it.
* Keep lines reasonably short; the existing code is often 80–100 columns.

## Files and encoding

* Every text file is UTF-8 without a byte order mark with CRLF line endings and
  one final newline, vendored trees included. `node
  resources/tools/tools.js normalize` rewrites the tree; `check` reports a file
  that drifted.
* Binary assets (`.bmp`, `.ico`, `.cur`, `.png`, `.jpg`) and the root `bin/`
  build output are exempt.
* `.rc` files stay ASCII: rc.exe reads them through `#pragma code_page(1252)`,
  so a non-ASCII character would be transcoded by the compiler.
* The live `notepad2.ini` is UTF-16 LE with a byte order mark because the
  profile API needs it; the copies under `resources/config/` stay UTF-8.

## Comments

* Explain *why*, not *what*. Avoid narrating obvious code.
* Keep the existing copyright headers when editing a file.
* Do not add a comment to every function; add one where behaviour is subtle.

## Error handling

* Check Win32 return values and clean up handles in reverse allocation order.
* Prefer `goto cleanup` only where the file already uses it.
* Return meaningful `BOOL`/`LRESULT` values; do not silently swallow failures.
* Never leak `HANDLE`, `HGLOBAL`, `HDC`, `GDI` objects or allocated buffers.

## Editing discipline

* Change one concern per commit.
* If a function is large, extract helpers rather than adding depth.
* Do not reformat unrelated lines; it makes review and bisecting harder.
* Do not delete unfamiliar code without understanding why it exists.
