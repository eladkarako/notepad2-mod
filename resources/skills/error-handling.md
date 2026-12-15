# Error handling

Notepad2-mod is C, so it cannot return `Result<T, E>` or use `?`. It borrows
the useful part of `anyhow`: one thread-local error value that keeps the root
cause and a short chain of contexts, so the message box can explain what the
program was doing when a Win32 call failed.

The implementation is `src/Error.h` and `src/Error.c`.

## API

```c
Err_Clear();                                  // start an operation
...
Err_CaptureLastError();                       // read GetLastError() now
Err_ContextFormat(L"Saving \"%ls\"", path);   // add a frame
...
WCHAR message[1024];
if (Err_Describe(message,COUNTOF(message)))
  MsgBox(MBWARN,IDS_ERR_SAVEFILE,path);
```

| Function | Purpose |
| --- | --- |
| `Err_Clear` | Forget the previous error. Call once at the start of an operation. |
| `Err_Capture(dwError)` | Record an explicit Win32 code. |
| `Err_CaptureLastError` | Record `GetLastError()` immediately after the failing call. |
| `Err_Context`, `Err_ContextFormat` | Add a human-readable frame, outermost first. |
| `Err_ContextLastError` | Add a frame and capture the current last error. |
| `Err_Describe` | Format the chain, one frame per line, ending with the cause. |

`Err_Describe` falls back to `Windows error N (0x........)` when
`FormatMessage` has no text for a code, and never dereferences an
uninitialised buffer. The chain is fixed-size and allocation-free, so
recording an error cannot fail.

## Rules

* Capture the code immediately after the failing call. Any later Win32 call
  (including `CloseHandle`) may overwrite it.
* Put the operation in a context, not the low-level API. Prefer
  `Writing "notepad2.ini"` over `WritePrivateProfileSection failed`.
* Call `Err_Clear()` at the start of a user-visible operation so a stale error
  is never attached to a new message box.
* Only `MsgBox` IDs that report an OS failure (`IDS_ERR_LOADFILE`,
  `IDS_ERR_SAVEFILE`, `IDS_CREATEINI_FAIL`, `IDS_WRITEINI_FAIL`,
  `IDS_EXPORT_FAIL`) append the chain. Other messages stay unchanged.
* Keep the UI text stable: the base message already names the file, so add a
  context only when it explains a nested step (settings, export, a fallback
  attempt).
* The state is thread-local. Work on the file watcher thread cannot clobber
  the UI thread's error.

## Allocation failures

Out-of-memory is a real failure, not an assert. Check `LocalAlloc`,
`GlobalAlloc` and `malloc` results on paths that can process large files or
long paths, free what was already allocated, and record
`ERROR_NOT_ENOUGH_MEMORY`. The file load and save paths guard their text
buffers this way; a NULL buffer used to reach `WriteFile` and truncate the
target file.

## Tests

* `resources/tools/tests/error-chain.c` covers ordering, unknown codes,
  truncation, clearing and thread isolation.
* `resources/tools/tests/error-dialog.c` launches the real application with a
  file that cannot be created and checks that the message box names the file,
  includes the captured cause and survives dismissal.
