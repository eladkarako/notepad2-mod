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

* The manifest already sets `longPathAware`.
* Do not derive paths into `WCHAR buf[MAX_PATH]`. Allocate based on the actual
  length or use `StringCch*` with a clearly sized buffer.
* Use the `\\?\` prefix for absolute paths where the API does not automatically
  handle long paths, or rely on `longPathAware` for modern APIs.
* When calling `GetFullPathNameW`, call it twice (size query, then fill) rather
  than assuming `MAX_PATH`.
* `MAX_PATH` occurrences are tracked by `check.cmd`. Reduce them over time.

## Encoding

* Internal text is UTF-8 / UTF-16 through Scintilla; do not assume the ANSI
  code page.
* Use `MultiByteToWideChar`/`WideCharToMultiByte` with explicit `CP_UTF8` where
  conversion is needed.
* Do not use `CP_ACP` for new code.

## Migration strategy

Convert gradually, function by function, with a build after each batch. Each
commit should be reviewable: "convert file-open path to wide APIs" is a good
commit; "convert everything" is not.
