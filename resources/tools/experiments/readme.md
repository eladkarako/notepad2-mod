# resources/tools/experiments

Small standalone experiments from the RTL (right-to-left) editor work, kept
so the findings and test tools are not lost when the temporary folder is
cleaned up. Nothing here is part of the application build.

## What is here

| File | Purpose |
| --- | --- |
| `rtl-text.cpp` | Win32 window with `WS_EX_LAYOUTRTL` that draws Hebrew and Arabic strings with both `ExtTextOutW` (the GDI path Scintilla uses) and Uniscribe `ScriptStringOut`, side by side. |
| `measure-uniscribe.cpp` | Console tool that prints Uniscribe text sizes and character-to-x mappings for Latin, Hebrew and Arabic on a `LAYOUT_RTL` memory DC. |
| `inspect-rtl.ps1` | Drives the built application with a temporary copy and `RTL=1` settings file, exercises Ctrl+Left Shift and Ctrl+Right Shift, and reports the editor's layout style. Optionally saves screenshots. |
| `samples/rtl-sample.txt` | UTF-8 sample text with Hebrew, Arabic, combining marks, mixed text and a long line. |
| `build.cmd` / `build.ps1` | Compiles the two C++ experiments into `bin/experiments` with the same Visual Studio toolchain used by the main build. |

## What the experiments showed

* Under `WS_EX_LAYOUTRTL`, GDI `ExtTextOutW` renders Hebrew and Arabic
  (including combining marks) as readably as Uniscribe. Notepad2 therefore
  uses Scintilla's ordinary GDI path and does not add a separate Uniscribe
  renderer.
* Scintilla's buffered `SurfaceGDI` creates a memory DC that did not inherit
  the device layout. Propagating `LAYOUT_RTL` from the compatible DC to the
  memory DC makes the RTL display and mirrored margins work consistently.
* The editor window alone carries `WS_EX_LAYOUTRTL`; the main window and the
  rest of the UI stay LTR. Windows mirrors the line-number margin and the
  scrollbars when the editor has that extended style.
* `GetLayout` on a screenshot/memory DC is a quick way to check the mirrored
  state without comparing pixels.

## Building and running

From this folder:

```bat
build.cmd
bin\experiments\rtl-text.exe
bin\experiments\measure-uniscribe.exe
```

`build.cmd` compiles into the git-ignored root `bin\experiments` directory.

Inspect a built application (defaults to `bin\x64\Release\notepad2.exe`):

```powershell
powershell -ExecutionPolicy Bypass -File inspect-rtl.ps1
powershell -ExecutionPolicy Bypass -File inspect-rtl.ps1 -Out C:\temp\rtl-shots
```

The script never runs the repository executable in place: it copies it to a
temporary folder with its own `rtl.ini`, starts it with `-n`, and removes the
temporary folder afterwards.
