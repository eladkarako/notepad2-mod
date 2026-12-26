# Testing and quality

Automated tests for a Win32 editor are limited, so quality comes from a mix of
static checks, clean builds and deliberate manual smoke tests.

## Tooling

`resources/tools/` is the single place for repeatable checks:

```bat
check.cmd                 :: scan src/ and report issues
check.cmd --strict        :: fail on any issue (use in CI)
check.cmd --quiet         :: summary only
lexlink.cmd --check       :: verify Scintilla lexer pruning is up to date
test.cmd                  :: compile and run the C helper tests
test.cmd path-helper-files:: run a single test by name
```

Run `check.cmd` before committing. New rules go in
`resources/tools/lib/checks.js`; keep them fast and deterministic.

When behaviour can be verified with a tiny program (path logic, string
helpers, encoding, number parsing), write a real test instead of a throwaway
script: add a `*.c` file with `wmain()` to `resources/tools/tests/` and list any
helper sources it needs on a `// uses:` line. `test.cmd` compiles it with the
same toolset and flags as the product (`/W4 /WX /MT`) and runs it. Never leave
ad-hoc `.c`/`.cmd` probes in a temp folder once the check is worth keeping.

Integration tests are ordinary test programs that launch the built
`notepad2.exe` and drive it with Win32 messages; shared helpers live in
`resources/tools/tests/integration_test.h`. The runner exports `NP2_TEST_EXE`
(the x64 Release or Debug executable); a test returns `77` when it has to skip
because the application has not been built. Prefer an integration test for
anything that only manifests in the real window procedure or the embedded
manifest, such as dialog lifetime, error message boxes, `longPathAware`, DPI
scaling, RTL layout, date-time dialogs, Base64 editor commands, menu check
states and long-menu wheel scrolling, and loading a file beyond `MAX_PATH`.

The folder currently holds 113 test programs (52 unit and 61 integration). The
runner compiles and runs them sequentially, ignores `.h` headers, writes
objects to `bin/tests/`, and accepts one test name as its only argument.

## Build gate

Every change must build for the architectures it affects:

* At minimum `build-x64.cmd` for a normal change.
* `build-all.cmd` before tagging a release or changing shared/platform code.

Treat warnings as defects. Do not disable a warning to hide a real problem.

## Manual smoke test

After changes that touch editing, files or UI, verify:

1. Launch, open a text file, edit, undo/redo, save, save-as.
2. Open a UTF-8 file with non-ASCII text; confirm round-trip is lossless.
3. Open a long path (over 260 chars) if the change touches path handling.
4. Open at least one highlighted file type (C, HTML, Python) and check colours.
5. Toggle folding, bookmarks and the toolbar.
6. Confirm settings persist to `notepad2.ini` and nothing is written to the
   registry (`reg query HKCU\Software\Notepad2` should show nothing new).
7. Resize across monitors with different DPI (if touching layout).

## Adding automated checks

* Prefer a `check` rule for anything that can be verified statically
  (banned APIs, size limits, formatting).
* Keep expected-failure baselines explicit and shrink them over time; do not
  blanket-disable a rule.
* A rule must print `file:line` and a fix hint so it is actionable.
* For a genuinely intentional finding, append `// check:allow <rule>` to the
  line (comma-separate rules, or omit the rule for all rules on that line) and
  explain why in a nearby comment. Do not use it to silence a real defect.
