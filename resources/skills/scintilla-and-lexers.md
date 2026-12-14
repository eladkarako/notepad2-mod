# Scintilla and lexers

Scintilla is the editing engine and the lexers provide syntax highlighting.
Upgrades are desirable but must preserve the current theme, colours and
behaviour.

## Versioning

* The bundled Scintilla version is recorded in `scintilla/version.txt`.
* Treat Scintilla as third-party code: prefer upstream files, keep local
  patches minimal and documented.
* When upgrading, update the project file lists (`scintilla/Scintilla.vcxproj`)
  to match the new source layout — files are added, renamed, split and removed
  between versions.
* Keep the build warning-clean at the project's warning level.

## Lexers

Notepad2 uses a subset of Scintilla's lexers. `resources/tools/bin/lexlink.cmd`
comments out unused `LINK_LEXER` entries in `scintilla/src/Catalogue.cxx` to
keep the binary small. After an upgrade, re-run it and verify the used lexer
names still exist.

Used lexer list lives in `resources/tools/lib/lexlink.js`. Update it only when
a lexer is intentionally added or removed.

## Preserving the look and feel

* The style/colour tables live in `src/Styles.c`. Do not change colours or
  fonts as part of an engine upgrade.
* Map new Scintilla style numbers to the existing palette; do not adopt
  upstream defaults.
* Verify folding, bookmarks, margin rendering, auto-completion and selection
  behaviour are unchanged.
* Keep keyword lists and style-to-lexer mappings stable unless the task says
  otherwise.

## Migration checklist

1. Replace the Scintilla sources with the target version.
2. Update `Scintilla.vcxproj` file lists and include directories.
3. Build all three architectures and fix compile errors.
4. Run `lexlink.cmd`.
5. Smoke-test: open each supported file type, fold, search, replace, save.
6. Commit the engine bump separately from lexer or theme changes.
