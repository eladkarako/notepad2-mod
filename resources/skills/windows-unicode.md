# Windows, Unicode and long paths

The project builds as a Unicode application (`CharacterSet=Unicode`). All new
code must use the wide Win32 APIs so behaviour is correct for every code page.

## Prefer W and ExW

* Use explicit wide APIs: `CreateFileW`, `FindFirstFileW`,
  `GetModuleFileNameW`, `GetPrivateProfileStringW`, ...
* When a file API has an extended variant that takes a path (e.g.
  `CreateFileW`), prefer it.
* For APIs with an `A`/`W` pair and no `Ex` variant, use the `W` form.
* For APIs where only an `Ex` variant adds the capability you need
  (e.g. `MoveFileExW`), use `ExW`.
* Never add new `...A` calls. The `check` tool flags a known list.

## Audit notes

The remaining `A` imports are intentional and belong to narrow or vendored
paths:

* UTF-8/ANSI document-buffer, clipboard and command-line helpers in `src/`
  (`GetCommandLineA`, clipboard text conversion, editor byte-buffer APIs).
* The vendored Scintilla GDI surface and mimalloc allocator internals.
* The Windows ANSI/Unicode code-page APIs that are called with explicit
  `CP_UTF8`/byte buffers where a wide form would not apply.

The Scintilla Windows layer itself uses the wide forms for its UI paths
(`SystemParametersInfoW`, `GetLocaleInfoW`, `AppendMenuW` via UTF-8 conversion,
`OutputDebugStringW`/`MessageBoxW` via UTF-8 conversion). Do not add new ANSI
imports; if a narrow API is truly required, document it next to a
`// check:allow` opt-out and keep the conversion explicit.

The existing code often calls the generic names (`lstrcpy`, `CreateFile`,
`GetPrivateProfileString`) which resolve to the wide version because `UNICODE`
and `_UNICODE` are defined. Prefer the explicit `W` name in new code so the
intent is obvious and mistakes are impossible.

## String types

* Use `WCHAR`/`wchar_t` and `LPWSTR`/`LPCWSTR` for text.
* Use `StringCch*` or explicit length-aware helpers for bounded copies.
* Avoid `lstrcat`/`lstrcpy` on paths; they cannot grow the buffer.
* Use `%s` with wide strings in `wsprintf`/`StringCchPrintf`; do not mix narrow
  and wide format specifiers.

## Long paths and removing limits

Long-path support needs both the manifest flag and correct code:

* The manifest sets `longPathAware`.
* `src/PathHelper.h` holds the shared long-path toolkit. Use it instead of the
  legacy SHLWAPI `Path*` helpers when a path may exceed `MAX_PATH`:
  * `MAX_PATH_LONG` (32767) for buffers that hold a complete path.
  * `PathGetModuleFileName`, `PathExpandEnvironmentStrings`,
    `PathCanonicalizeLong` for the corresponding Win32 calls without the
    `MAX_PATH` ceiling.
  * `PathAppendLong`, `PathRemoveFileSpecLong`, `PathRenameExtensionLong` as
    long-path-aware replacements for `PathAppend`, `PathRemoveFileSpec` and
    `PathRenameExtension`.
  * `PathToExtendedPath` / `PathFromExtendedPath` to add or strip a `\\?\`
    (or `\\?\UNC\`) prefix for file APIs.
  * `PathCreateDirectoryTree` to create a directory chain beyond `MAX_PATH`.
  * `PathCreateFile`, `PathGetFileAttributes`, `PathSetFileAttributes`,
    `PathFileExistsLong`, `PathFindFirstFile` are drop-in file API wrappers
    that add the extended prefix automatically only when a path is long.
* Do not format a path into `WCHAR buf[MAX_PATH]`. Use `MAX_PATH_LONG` (or a
  heap buffer sized from the real length) for full paths; reserve `MAX_PATH`
  for display-only excerpts.
* Prefer size-query calls (e.g. `GetFullPathNameW` twice) over assuming a size.
* `MAX_PATH` occurrences are tracked by `check.cmd`; the code base now reports
  zero. Keep it there: `MAX_PATH_LONG` is the intended replacement and is not
  flagged. If a fixed `MAX_PATH` is genuinely required (a Win32 struct field, a
  length threshold), append `// check:allow max-path` and explain why.

## Encoding

* Internal text is UTF-8 / UTF-16 through Scintilla; do not assume the ANSI
  code page.
* Use `MultiByteToWideChar`/`WideCharToMultiByte` with explicit `CP_UTF8` where
  conversion is needed.
* Do not use `CP_ACP` for new code.
* Wide input that the document code page cannot represent triggers
  `SCN_NEEDENCODING`; the host promotes the document to UTF-8 via
  `EditPromoteToUTF8` (or `EditReplaceSelectionWide`) instead of converting
  through a lossy code page. Scintilla code page `0` maps to Windows-1252 via
  `EditSciCodePage`.

## Migration strategy

Convert gradually, function by function, with a build after each batch. Each
commit should be reviewable: "convert file-open path to wide APIs" is a good
commit; "convert everything" is not.
