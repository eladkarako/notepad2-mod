# Notepad2-mod

> *A modified version (fork) of Notepad2 based on Kai Liu's and other people's patches.*

[![Build status](https://img.shields.io/appveyor/ci/XhmikosR/notepad2-mod/master.svg)](https://ci.appveyor.com/project/XhmikosR/notepad2-mod/branch/master)
[![Coverity Scan Build Status](https://img.shields.io/coverity/scan/1113.svg)](https://scan.coverity.com/projects/1113)

## Changes compared to the official Notepad2:

* Code folding
* Support for bookmarks
* Option to mark all occurrences of a word
* Word auto-completion
* Syntax highlighting support for AutoHotkey, AutoIt3, AviSynth, Bash, CMake, CoffeeScript,
  Inno Setup, LaTeX, Lua, Markdown, NSIS, Ruby, Tcl, YAML and VHDL scripts
* Improved support for NFO ANSI art
* Support for replacing Windows Notepad using a clean, unintrusive registry-based method
* Other various minor changes and tweaks

## Supported Operating Systems:

* Windows 10 and 11 (x86, x64 and ARM64)
* The executable is portable: no installer, no registry writes, static C runtime

## [Screenshots](https://xhmikosr.github.io/notepad2-mod/screenshots)

## Notes:

* If you find any bugs or have any suggestions for the implemented lexers (and **not** only)
  feel free to **provide patches/pull requests**. Without patches or pull requests chances are
  that nothing will be fixed/implemented.
* I'm not interested in any **localization** of Notepad2.

## Contributors:

* [Kai Liu](http://code.kliu.org/misc/notepad2/)
* [RL Vision](http://www.rlvision.com/notepad2/about.asp)
* Aleksandar Lekov
* Bruno Barbieri
* Everyone else on [GitHub](https://github.com/XhmikosR/notepad2-mod/graphs/contributors)

## More information:

* [Official Notepad2 website](http://www.flos-freeware.ch/notepad2.html)
* [Code folding usage guide](https://github.com/XhmikosR/notepad2-mod/wiki/Code-Folding-Usage)

## Changed keyboard shortcuts compared to Notepad2:

* <kbd>Ctrl+Alt+F2</kbd>       Expand selection to next match.
* <kbd>Ctrl+Alt+Shift+F2</kbd> Expand selection to previous match.
* <kbd>Ctrl+Shift+Enter</kbd>  New line with toggled auto indent option.

## Building

Requirements: Visual Studio 2026 with the **Desktop development with C++**
workload and Node.js. The solution is `build/Notepad2.sln` and builds x86,
x64 and ARM64, producing `notepad2.exe`. The version is date based and comes
from `version.txt` (`YY.MM.DD`); the configuration file follows the executable
name (`notepad2.exe` → `notepad2.ini`).

Convenience wrappers live in `resources/tools/bin`:

```bat
resources\tools\bin\build-all.cmd     :: x86 + x64 + ARM64, Release
resources\tools\bin\build-x64.cmd     :: x64 Release
resources\tools\bin\check.cmd         :: static code-quality scan
```

See `resources/tools/readme.md` for the full command reference and
`resources/skills/readme.md` for project conventions.
