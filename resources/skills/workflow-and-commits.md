# Workflow and commits

## Commits

* Make **small, themed commits**. One concern per commit:
  * tooling/infrastructure,
  * resource reorganisation,
  * build/toolset migration,
  * Unicode/W-API conversion (per area),
  * Scintilla/lexer upgrade,
  * docs.
* Do **not push**. Commits stay local until the user asks.
* Build (and run `check.cmd`) after each themed commit so the history stays
  bisectable.
* Write imperative, scoped messages, e.g.:
  * `tools: add Node.js build and check infrastructure`
  * `resources: move icons, manifest and config under resources/`
  * `build: migrate to Visual Studio 2026 (v145) and add ARM64`
* Do not mix formatting-only changes with behaviour changes.

## Version and changelog

* `version.txt` is the build date (`YY.MM.DD`), not a per-commit counter. Bump it
  only for a newer build, normally when the calendar date changes, in the same
  change that starts the new top section of `changelog.txt`. Commits made on the
  same day share the version.
* Add the lines for a themed commit to the current top section of
  `changelog.txt` once the commit exists, so the recorded hash is the real one.
  The project pattern is a separate `changelog: ...` commit. Keep hashes plain:
  GitHub turns them into links.
* Update `README.md` (feature, threading and test tables) and the matching skill
  when the change adds or alters behaviour; documentation ships with the code.
* Do not invent a version for a feature and do not rewrite older changelog
  sections; the only allowed edit there is filling in a missing commit hash.
  The upstream history at the end of `changelog.txt` keeps the original release
  dates and order, with one line per change and the repository commit that
  introduced that line in parentheses.

## Before committing

1. `node resources/tools/tools.js version` (or rely on the build) and confirm
   `version.txt` is the date of the build you are making.
2. `node resources/tools/tools.js check` — review new findings.
3. Build the affected architectures.
4. `git status` — ensure no generated files (`bin/`, `src/VersionRev.h`) are
   staged.
5. `git diff --stat` — confirm the change is focused.

## Files that must not be committed

* `bin/` build outputs
* `src/VersionRev.h` (generated)
* editor/IDE user files (`*.user`, `*.suo`, `.vs/`)
* `resources/manifest/app.manifest` is tracked; it is no longer generated.

## Branching

Work on `master` locally unless the user asks for a branch/worktree. If a large
migration needs isolation, create a worktree and keep `master` buildable.

## Communication

* Report what changed, which architectures built, and any remaining findings.
* If a change cannot be completed safely, stop and explain rather than forcing
  it.
