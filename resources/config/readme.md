# resources/config

Notepad2-mod keeps its settings in a single Win32 profile file, `notepad2.ini`.
Nothing is written to the registry during normal use. This folder holds two
versions of that file:

| File | Role |
| --- | --- |
| `minimal/notepad2.ini` | The portable default. It is compiled into the executable as an `RCDATA` resource and written verbatim when a settings file has to be created, so a fresh copy starts from a known state. |
| `full/notepad2.ini` | The reference file. It lists every section and key the application understands, plus the built-in style values of all lexers. It is not embedded and not required at runtime. |

Both files are plain UTF-8 without a byte order mark with CRLF line endings,
like every text file in this repository. The live settings file is different:
when the application creates one it writes the same content as UTF-16 LE with a
byte order mark, because the Windows profile functions only treat a file as
Unicode when that mark is present. `CreateIniFileEx` transcodes the embedded
UTF-8 resource for that. An existing ANSI or UTF-8 file is still read.

## How the settings file is found

1. `notepad2.exe -f <path>` uses the given file, whether it exists or not.
   `-f0` (or `-fO`) disables the settings file for that run.
2. Otherwise the application looks for an `.ini` named after the executable in
   the executable's folder: a renamed `editor.exe` reads `editor.ini`.
3. A `<name>.ini` found that way may redirect to another file with the key
   `notepad2.ini` in the `[notepad2]` section. Two redirections are followed, so
   an administrator copy can point to a per-user file, which in turn points to a
   custom file. Environment variables are expanded, and a relative value is
   resolved next to the executable.
4. If the file is missing, the next "Save Settings Now" (`F7`) creates it from
   the embedded minimal configuration. The previous behaviour, an empty file
   with only the `[notepad2]` header, is kept as a fallback when the resource is
   unavailable.
5. `-f0` removes the file from the picture entirely: nothing is read and nothing
   is saved, including the "Save Settings Now" command.

A value of `*?` is stored internally for "no settings file" and never needs to
appear in a file.

## Format rules

* Sections are `[Name]`, keys are `Name=Value`. Section and key names are
  case-insensitive.
* `;` starts a comment (a full line is safest; inline comments are not
  stripped from values).
* Booleans are `0` or `1`. Empty values mean "not specified" and fall back to
  the default listed below.
* Out-of-range numbers are clamped to the range shown in the tables.
* Paths may be absolute, relative to the application folder, or built from
  environment variables such as `%APPDATA%`. The application also understands
  `%CSIDL:MYDOCUMENTS%` when it writes relative paths.
* The application saves `[Settings]`, `[Settings2]`, `[Styles]`,
  `[Custom Colors]`, `[Window]` and the three MRU sections on exit when
  `SaveSettings=1`. The (re)written file is grouped by section, so hand-written
  comments in the live file are not preserved; keep a pristine copy of
  `full/notepad2.ini` if you want documented defaults.

## [notepad2]

| Key | Default | Meaning |
| --- | --- | --- |
| `notepad2.ini` | *(none)* | Redirect to another settings file. Relative paths are resolved next to the executable; two redirections are followed. |

## [Settings]

| Key | Default | Meaning |
| --- | --- | --- |
| `SaveSettings` | `1` | Save the editor settings when the application exits. |
| `SaveRecentFiles` | `0` | Remember the most recently used files. |
| `SaveFindReplace` | `0` | Remember the last search and replacement strings. |
| `CloseFind` | `0` | Close the find dialog after a successful search. |
| `CloseReplace` | `0` | Close the replace dialog after a replacement. |
| `NoFindWrap` | `0` | Do not wrap around at the end of the document when searching. |
| `OpenWithDir` | Desktop | Initial folder of the "Open With" dialog. |
| `Favorites` | Documents | Folder shown by the favorites dialog. |
| `PathNameFormat` | `0` | Window title: `0` filename only, `1` filename and directory, `2` full path. The "text excerpt" view overrides all three. |
| `WordWrap` | `0` | Enable word wrap. |
| `WordWrapMode` | `0` | `0` wrap between words, `1` wrap between any glyphs. |
| `WordWrapIndent` | `0` | `0` none, `1` one character, `2` two characters, `3` one indent level, `4` two levels, `5` same as the first subline, `6` one level more than the first subline. |
| `WordWrapSymbols` | `22` | Two digits: units = marker before the wrap, tens = marker after the wrap. Each digit is `0` none, `1` near the text, `2` near the window borders. |
| `ShowWordWrapSymbols` | `0` | Show the markers selected by `WordWrapSymbols`. |
| `MatchBraces` | `1` | Highlight matching braces. |
| `AutoCloseTags` | `0` | Insert the closing tag when `</` is typed in markup. |
| `HighlightCurrentLine` | `0` | Highlight the line containing the caret. |
| `AutoIndent` | `1` | Keep the indentation of the previous line. |
| `AutoCompleteWords` | `0` | Offer words already present in the document in the autocompletion list. |
| `ShowIndentGuides` | `0` | Draw indentation guides. |
| `TabsAsSpaces` | `1` | Insert spaces instead of tab characters. |
| `TabIndents` | `1` | The Tab key indents the selection. |
| `BackspaceUnindents` | `0` | Backspace removes one indentation level. |
| `TabWidth` | `2` | Tab width in characters, `1`..`256`. |
| `IndentWidth` | `0` | Indentation level, `0`..`256`; `0` follows `TabWidth`. |
| `MarkLongLines` | `0` | Show the long line marker at `LongLinesLimit`. |
| `LongLinesLimit` | `72` | Long line column, `0`..`4096`. |
| `LongLineMode` | `1` | `1` vertical line, `2` shaded background. |
| `ShowSelectionMargin` | `0` | Show the selection margin next to the line numbers. |
| `ShowLineNumbers` | `1` | Show the line number margin. |
| `ShowCodeFolding` | `1` | Show the folding margin. |
| `MarkOccurrences` | `3` | Highlight other occurrences of the word at the caret: `0` off, `1` red, `2` green, `3` blue. |
| `MarkOccurrencesMatchCase` | `0` | Match case when marking occurrences. |
| `MarkOccurrencesMatchWholeWords` | `1` | Only mark whole words. |
| `ViewWhiteSpace` | `0` | Show spaces and tabs. |
| `ViewEOLs` | `0` | Show line ending characters. |
| `DefaultEncoding` | `0` | Encoding for new files and for files without a signature: `0` system default, `1` UTF-16 LE with BOM, `2` UTF-16 BE with BOM, `3` UTF-8, `4` UTF-8 with signature, `5` OEM, `6` UTF-16 LE, `7` UTF-16 BE, `8` UTF-7, or a Windows code page number such as `1252`. |
| `RTL` | `0` | Start the editor in right-to-left layout and enable `Ctrl` + right `Shift` (RTL) / `Ctrl` + left `Shift` (LTR) switching. Off by default; while off, the shortcuts do nothing. The Settings menu entry "Right-to-Left Editing" toggles this setting and mirrors or unmirrors the editor immediately; Save Settings Now or exit writes it. Only the editor area is mirrored: the line-number margin moves to the right and the scrollbars move to the left; the long-line marker is mirrored too, and selection/Goto keep document positions. |
| `SkipUnicodeDetection` | `0` | Do not guess the encoding of unidentified files. |
| `LoadASCIIasUTF8` | `0` | Open 7-bit ASCII files in UTF-8 mode. |
| `LoadNFOasOEM` | `1` | Open 8-bit `.nfo` and `.diz` files in DOS-437 mode. |
| `NoEncodingTags` | `0` | Ignore encoding tags (such as `<?xml encoding?>`) when detecting the encoding. |
| `DefaultEOLMode` | `0` | Line endings for new files: `0` CRLF, `1` LF, `2` CR. |
| `FixLineEndings` | `1` | Normalize mixed line endings when a file is loaded. |
| `FixTrailingBlanks` | `0` | Remove trailing blanks when a file is saved. |
| `PrintHeader` | `1` | `0` filename, date and time, `1` filename and date, `2` filename, `3` blank. |
| `PrintFooter` | `0` | `0` page number, `1` blank. |
| `PrintColorMode` | `3` | `0` normal, `1` invert light, `2` black on white, `3` color on white, `4` color on white except line numbers. |
| `PrintZoom` | `10` | Print zoom plus ten, so `10`..`30` means 100%..300%. |
| `PrintMarginLeft` | `-1` | Left margin in thousandths of an inch; `-1` uses the locale default (1 inch, 2 inches for metric locales). |
| `PrintMarginTop` | `-1` | Top margin, same units. |
| `PrintMarginRight` | `-1` | Right margin, same units. |
| `PrintMarginBottom` | `-1` | Bottom margin, same units. |
| `SaveBeforeRunningTools` | `0` | Save the document before a tool or web template runs. |
| `FileWatchingMode` | `0` | `0` do nothing when the file changes on disk, `1` show a notification, `2` reload automatically while the buffer is unmodified. |
| `ResetFileWatching` | `1` | Reset the notification state when another file is opened. |
| `EscFunction` | `0` | `0` nothing, `1` minimize, `2` exit. |
| `AlwaysOnTop` | `0` | Keep the window above other windows. |
| `MinimizeToTray` | `0` | Minimize to the notification area. |
| `TransparentMode` | `0` | Make the window translucent (see `OpacityLevel`). |
| `ToolbarButtons` | *(built-in)* | Space separated button list. Each number is one plus the offset from the first toolbar command (so `1` is New, `2` Open, `4` Save, ...) and `0` inserts a separator. |
| `ShowToolbar` | `1` | Show the toolbar. |
| `ShowStatusbar` | `1` | Show the status bar. |
| `MenuIcons` | `0` | Show semi-transparent, sunken Fluent UI System Icons next to main-menu, submenu and context-menu entries. Off by default to preserve the original look. |
| `ScrollMenus` | `0` | Cap long menus at 75% of the monitor work area (and at the space below the menu bar when the window is low) so Windows adds scroll arrows only when the menu would be too tall or cropped. While the pointer is over a capped, scrollable popup, the mouse wheel scrolls it by the Windows wheel step (`SPI_GETWHEELSCROLLLINES`, five items for page scrolling). Off by default. |
| `EncodingDlgSizeX` | `256` | Width of the default encoding dialog. |
| `EncodingDlgSizeY` | `262` | Height of the default encoding dialog. |
| `RecodeDlgSizeX` | `256` | Width of the recode dialog. |
| `RecodeDlgSizeY` | `262` | Height of the recode dialog. |
| `FileMRUDlgSizeX` | `412` | Width of the recent files dialog. |
| `FileMRUDlgSizeY` | `376` | Height of the recent files dialog. |
| `OpenWithDlgSizeX` | `384` | Width of the Open With dialog. |
| `OpenWithDlgSizeY` | `386` | Height of the Open With dialog. |
| `FavoritesDlgSizeX` | `334` | Width of the favorites dialog. |
| `FavoritesDlgSizeY` | `316` | Height of the favorites dialog. |
| `FindReplaceDlgPosX` | `0` | Horizontal position of the find/replace dialog, `0` for automatic placement. |
| `FindReplaceDlgPosY` | `0` | Vertical position of the find/replace dialog, `0` for automatic placement. |

`IndentWidth=0` (the default) means "follow `TabWidth`", which is why the
default indentation is two columns even though tab width is two.

## [Settings2]

| Key | Default | Meaning |
| --- | --- | --- |
| `StickyWindowPosition` | `0` | Freeze the window placement: it is stored once and no longer updated on exit. |
| `ReuseWindow` | `0` | Reuse an existing window when another file is opened (`/r` or `--reuse` on the command line). |
| `SingleFileInstance` | `0` | Allow a single file argument only (`/rs` or `--reuse-single` on the command line). |
| `MultiFileArg` | `0` | Accept multiple file arguments without quotes (`+` or `--multi-file` on the command line). |
| `RelativeFileMRU` | `1` | Store recent files relative to the application folder when possible. |
| `PortableMyDocs` | `1` | Also store paths below the Documents folder as `%CSIDL:MYDOCUMENTS%`. Defaults to `RelativeFileMRU`. |
| `DefaultExtension` | `txt` | Extension added by the save dialog. |
| `DefaultDirectory` | *(empty)* | Initial folder of the open and save dialogs; environment variables are expanded. |
| `FileDlgFilters` | *(empty)* | Custom filter list for the open dialog, `Description&#124;pattern&#124;...` pairs. Empty means "build filters from the lexer extension lists". |
| `FileCheckInverval` | `2000` | Poll interval for file change notification, in milliseconds. The misspelling is historical and must be kept. |
| `AutoReloadTimeout` | `2000` | Quiet period after the last detected change before the file-change notification fires, in milliseconds. |
| `FileLoadWarningMB` | `1` | Ask before loading a file larger than this many megabytes; `0` never asks. |
| `OpacityLevel` | `75` | Transparency percentage used by `TransparentMode`, `0`..`100`. |
| `NoFadeHidden` | `0` | Show hidden files in the Open With and favorites dialogs without fading them. |
| `ToolbarLook` | `1` on XP and later, otherwise `2` | `0` default, `1` alpha blended, `2` grayscale. |
| `SimpleIndentGuides` | `0` | Draw indentation guides from the real indentation only, without looking ahead for the next line. Can be toggled from Settings > Simple Indent Guides and is saved immediately. |
| `NoHTMLGuess` | `0` | Do not guess the Web Source Code scheme for files whose text starts with `<`. Can be toggled from Settings > No HTML Guess and is saved immediately. |
| `NoCGIGuess` | `0` | Do not guess the Perl scheme for `.cgi` and `.fcgi` files or from a shebang line. Can be toggled from Settings > No CGI Guess and is saved immediately. |
| `NoFileVariables` | `0` | Ignore editor modelines such as `-*- coding: utf-8 -*-`. Can be toggled from Settings > Ignore File Variables and is saved immediately. |
| `filebrowser.exe` | *(empty)* | Program started by the "Browse" command, optionally with arguments. Empty looks for `metapath.exe` next to the executable. |
| `DateTimeShort` | *(empty)* | Windows date/time picture format for Insert Short Date and the short preview in Settings > Date-Time Format; empty uses the locale short date and time without seconds. Legacy `%`/strftime specifiers are accepted. |
| `DateTimeLong` | *(empty)* | Windows date/time picture format for Insert Long Date and the long preview; empty uses the locale long date and time without seconds. Legacy `%`/strftime specifiers are accepted. |
| `DpiScale` | `100` | Program-wide DPI scale percentage, clamped to `50`..`300`. `100` keeps the baseline layout; changing it in Settings > DPI Scaling scales the editor, margins, dialogs, bars, menu icons and status panes immediately. |
| `TimeStamp` | `\$Date:[^\$]+\$ &#124; $Date: %Y/%m/%d %H:%M:%S $` | Regular expression and replacement used by the "Time Stamps" command, separated by `&#124;`. |
| `WebTemplate1` | *(empty)* | Command started by "Web Action 1"; `%s` is replaced by the current single-line selection (up to 500 characters). |
| `WebTemplate2` | *(empty)* | Command started by "Web Action 2". |
| `ShellAppUserModelID` | `(default)` | Explicit AppUserModelID for jump lists and taskbar grouping. `(default)` keeps the system default. |
| `ShellUseSystemMRU` | `0` | Also add opened files to the system recent documents list. Can be toggled from Settings > Add to System Recent Documents and is saved immediately. |

## [Suppressed Messages]

Every entry is `Key=1` once the "don't show this message again" checkbox was
ticked. Suppressed confirmations answer "Yes" (or "OK") automatically, so
suppressing a question also accepts its consequence.

| Key | Message that is suppressed |
| --- | --- |
| `MsgStickyWinPos` | Notice that a sticky window position ignores the current screen resolution. |
| `MsgFileSizeWarning` | Confirmation before loading a file above `FileLoadWarningMB`. |
| `MsgConv1` | Confirmation before converting tabs to spaces on load. |
| `MsgConv2` | Confirmation before converting line endings on load. |
| `MsgConv3` | Warning that characters cannot be represented in the selected encoding (data loss on save). |
| `MsgEncodingMismatch` | Warning that the detected encoding does not match the document. |
| `MsgNotFound` | "Text not found" notification. |
| `MsgFindWrap1` | Confirmation before wrapping a search around the end of the document. |
| `MsgFindWrap2` | Confirmation before wrapping a replace around the end of the document. |
| `MsgReplaceCount` | Replacement count notification. |

The minimal configuration does not suppress anything. The reference file lists
the keys so they are easy to add.

## [Window]

The window position is stored per screen resolution, so the keys depend on the
current display. On a 1920x1080 screen they are:

| Key | Default | Meaning |
| --- | --- | --- |
| `1920x1080 PosX` | `CW_USEDEFAULT` | Left edge of the restored window. |
| `1920x1080 PosY` | `CW_USEDEFAULT` | Top edge. |
| `1920x1080 SizeX` | `CW_USEDEFAULT` | Width. |
| `1920x1080 SizeY` | `CW_USEDEFAULT` | Height. |
| `1920x1080 Maximized` | `0` | `1` when the window was maximized. |

With `StickyWindowPosition=1` the placement is stored once and no longer written
when the application exits, so windows always open at the frozen position.

## [Toolbar Images]

All three values are optional file names; relative names are searched in the
application folder, then along `PATH`. Missing or unreadable files fall back to
the embedded toolbar bitmap.

| Key | Default | Meaning |
| --- | --- | --- |
| `BitmapDefault` | *(embedded)* | Normal button bitmap. It must contain 25 equally wide images. |
| `BitmapHot` | *(none)* | Bitmap for hot (hovered) buttons. |
| `BitmapDisabled` | *(none)* | Bitmap for disabled buttons. |

## [Toolbar Labels]

Keys `01` through `24` give a text label to the n-th toolbar button, counted in
display order and skipping separators. A label turns the corresponding button
into a text button with an automatically sized width. The reference file
comments out a suggestion for every key.

```ini
[Toolbar Labels]
01=New
02=Open
04=Save
```

## [Custom Colors]

Sixteen color slots used by the Windows color picker. Keys `01`..`16`, values
`#RRGGBB`. The defaults are the Notepad2 palette:

| Keys | Colors |
| --- | --- |
| `01`..`04` | `#000000`, `#0A246A`, `#3A6EA5`, `#003CE6` |
| `05`..`08` | `#006633`, `#608020`, `#648000`, `#A46000` |
| `09`..`12` | `#FFFFFF`, `#FFFFE2`, `#FFF1A8`, `#FFC000` |
| `13`..`16` | `#FF4000`, `#C80000`, `#B000B0`, `#B28B40` |

## [Styles]

| Key | Default | Meaning |
| --- | --- | --- |
| `Use2ndDefaultStyle` | `0` | Use the "2nd ..." style set of the Default Text scheme. |
| `DefaultScheme` | `0` | Scheme used for documents without a matching extension. The value is the index from the lexer table below. |
| `AutoSelect` | `1` | Pick a scheme from the file name extension. |
| `SelectDlgSizeX` | `304` | Width of the scheme select dialog. |
| `SelectDlgSizeY` | `324` | Height of the scheme select dialog. |

## Lexer sections

Each lexer has its own section, named exactly as in the first column. Two kinds
of keys exist:

* `FileNameExtensions` - semicolon separated list of extensions used by
  `AutoSelect` and by the open dialog filters.
* One key per style, named as shown in the Scheme dialog, with a style value
  described in the next section. Unknown keys are ignored; missing keys keep the
  built-in default.

| Index | Section | Scintilla lexer | Default extensions | Styles |
| --- | --- | --- | --- | --- |
| 0 | `Default Text` | `SCLEX_NULL` | `txt; text; wtx; log; asc; doc; diz; nfo` | 24 |
| 1 | `Web Source Code` | `SCLEX_HTML` | `html; htm; asp; aspx; shtml; htd; xhtml; php; php3; phtml; htt; cfm; tpl; dtd; hta; htc` | 54 |
| 2 | `XML Document` | `SCLEX_XML` | `xml; xsl; rss; svg; xul; xsd; xslt; axl; rdf; xaml; vcproj` | 12 |
| 3 | `CSS Style Sheets` | `SCLEX_CSS` | `css` | 18 |
| 4 | `C/C++ Source Code` | `SCLEX_CPP` | `c; cpp; cxx; cc; h; hpp; hxx; hh; m; mm; idl; inl; odl` | 8 |
| 5 | `C# Source Code` | `SCLEX_CPP` | `cs` | 10 |
| 6 | `Resource Script` | `SCLEX_CPP` | `rc; rc2; rct; rh; r; dlg` | 8 |
| 7 | `Makefiles` | `SCLEX_MAKEFILE` | `mak; make; mk; dsp; msc; msvc` | 6 |
| 8 | `VBScript` | `SCLEX_VBSCRIPT` | `vbs; dsm` | 8 |
| 9 | `Visual Basic` | `SCLEX_VB` | `vb; bas; frm; cls; ctl; pag; dsr; dob` | 8 |
| 10 | `JavaScript` | `SCLEX_CPP` | `js; jse; jsm; json; as` | 8 |
| 11 | `Java Source Code` | `SCLEX_CPP` | `java` | 8 |
| 12 | `Pascal Source Code` | `SCLEX_PASCAL` | `pas; dpr; dpk; dfm; inc; pp` | 9 |
| 13 | `Assembly Script` | `SCLEX_ASM` | `asm` | 12 |
| 14 | `Perl Script` | `SCLEX_PERL` | `pl; pm; cgi; pod` | 31 |
| 15 | `Configuration Files` | `SCLEX_PROPERTIES` | `ini; inf; reg; cfg; properties; oem; sif; url; sed; theme` | 5 |
| 16 | `Batch Files` | `SCLEX_BATCH` | `bat; cmd` | 7 |
| 17 | `Diff Files` | `SCLEX_DIFF` | `diff; patch` | 8 |
| 18 | `SQL Query` | `SCLEX_SQL` | `sql` | 8 |
| 19 | `Python Script` | `SCLEX_PYTHON` | `py; pyw` | 12 |
| 20 | `Apache Config Files` | `SCLEX_CONF` | `conf; htaccess` | 6 |
| 21 | `PowerShell Script` | `SCLEX_POWERSHELL` | `ps1; psd1; psm1` | 10 |
| 22 | `NSIS Script` | `SCLEX_NSIS` | `nsi; nsh` | 15 |
| 23 | `Inno Setup Script` | `SCLEX_INNOSETUP` | `iss; isl; islu` | 11 |
| 24 | `Ruby Script` | `SCLEX_RUBY` | `rb; ruby; rbw; rake; rjs; Rakefile; gemspec` | 16 |
| 25 | `Lua Script` | `SCLEX_LUA` | `lua` | 13 |
| 26 | `Shell Script` | `SCLEX_BASH` | `sh` | 14 |
| 27 | `Tcl Script` | `SCLEX_TCL` | `tcl; itcl` | 9 |
| 28 | `AutoIt3 Script` | `SCLEX_AU3` | `au3` | 13 |
| 29 | `LaTeX Files` | `SCLEX_LATEX` | `tex; latex; sty` | 7 |
| 30 | `ANSI Art` | `SCLEX_NULL` | `nfo; diz` | 4 |
| 31 | `AutoHotkey Script` | `SCLEX_AHK` | `ahk; ia; scriptlet` | 20 |
| 32 | `Cmake Script` | `SCLEX_CMAKE` | `cmake; ctest` | 13 |
| 33 | `AviSynth Script` | `SCLEX_AVS` | `avs; avsi` | 11 |
| 34 | `Markdown` | `SCLEX_MARKDOWN` | `md; markdown; mdown; mkdn; mkd` | 18 |
| 35 | `YAML` | `SCLEX_YAML` | `yaml; yml` | 10 |
| 36 | `VHDL` | `SCLEX_VHDL` | `vhdl; vhd` | 12 |
| 37 | `Coffeescript` | `SCLEX_COFFEESCRIPT` | `coffee; Cakefile` | 13 |

`SCLEX_AHK` is the project's own AutoHotkey lexer; the others come from
Lexilla. `ANSI Art` deliberately uses the null lexer.

The `Default Text` section is special: it holds 24 style keys, of which the
first 12 are the primary set and the last 12 are the "2nd ..." set selected by
`Use2ndDefaultStyle`.

## Style values

A style value is a semicolon separated list of tokens. Order does not matter
and unknown tokens are ignored.

| Token | Meaning |
| --- | --- |
| `font:<name>` | Font face. `font:Default` selects Consolas when installed, otherwise Lucida Console. |
| `size:<n>` | Font size in points. `size:+n` and `size:-n` are relative to the base font size of the scheme. |
| `fore:#RRGGBB` | Foreground color. |
| `back:#RRGGBB` | Background color. |
| `bold`, `italic`, `underline` | Font attributes. |
| `eolfilled` | Extend the background to the full line. |
| `case:u`, `case:l` | Force upper or lower case. |
| `charset:<n>` | Character set passed to the font. |
| `alpha:<0-255>` | Alpha value for selection and marker colors. |
| `smoothing:none`, `smoothing:standard`, `smoothing:cleartype`, `smoothing:default` | Font smoothing. |

Examples:

```ini
[Default Text]
Default Style=font:Lucida Console; size:10
Margins and Line Numbers=size:-2; fore:#FF0000
Selected Text (Colors)=back:#0A246A; eolfilled; alpha:95
```

`full/notepad2.ini` contains the complete value list for every lexer, so it can
be copied, edited and imported back with "Import" in the Scheme dialog, or
placed next to the executable as a starting point.

## Recent file and search history

Three sections hold the history. They are managed by the application and are
normally left empty in the shipped files.

| Section | Items | Contents |
| --- | --- | --- |
| `[Recent Files]` | 32 | Keys `01`..`32`, newest first. Paths may be relative to the application folder or use `%CSIDL:MYDOCUMENTS%`. |
| `[Recent Find]` | 16 | Keys `01`..`16`, newest search string first. |
| `[Recent Replace]` | 16 | Keys `01`..`16`, newest replacement string first. |

History is only written when `SaveRecentFiles` or `SaveFindReplace` is enabled.
`[Recent Files]` can also be mirrored to the Windows recent documents list with
`ShellUseSystemMRU=1`.

## Saving and reloading

* Settings are read once at startup. Editing the file while the application is
  running has no effect until the next start.
* `F7` ("Save Settings Now") writes the current state, creating the file from the
  embedded default if needed.
* `SaveSettings=1` writes the same state when the last window closes.
  `SaveSettings=0` leaves the file untouched, which is useful for a read-only
  configuration shared by several users.
* Modified schemes are written only when they were changed in the current
  session; an untouched file keeps its lexer sections as they are.
