# Project skills

Guidance for AI agents and contributors working on Notepad2-mod. The project is
a long-lived native Win32 text editor: a large part of this advice is generic
engineering discipline, and the final sections call out project specifics.

Read `do-and-do-not.md` first, then the topic relevant to the task.

## Index by theme

### Foundations
* [Code style](code-style.md) — C/C++ conventions, naming, formatting.
* [Workflow and commits](workflow-and-commits.md) — small themed commits, no push.
* [Do and do not](do-and-do-not.md) — quick rules and common traps.

### Windows and Unicode
* [Windows, Unicode and long paths](windows-unicode.md) — W/ExW APIs, wide
  strings, `MAX_PATH`, portability of paths.

### Build and release
* [Build and release](build-and-release.md) - Visual Studio 2026, toolsets,
  static CRT, linker hardening, architectures, optimized x64 Release and ReleaseBaseline.

### Runtime
* [Performance and threading](performance-and-threading.md) — moving work off
  the UI thread, safe concurrency.
* [Scintilla and lexers](scintilla-and-lexers.md) — engine/lexer upgrades while
  preserving the theme.

### Quality
* [Testing and quality](testing-and-quality.md) — the tooling folder, static
  checks, manual smoke tests.

## How to use these files

1. Pick the doc that matches the task.
2. Follow the rules; when a rule conflicts with the codebase, prefer the
   existing local pattern unless the task is an intentional migration.
3. Keep the look and feel stable unless a change is explicitly requested.
4. Prefer small, reversible changes with a build after each themed commit.
