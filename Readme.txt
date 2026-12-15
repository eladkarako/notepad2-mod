
=======================================================================
=                                                                     =
=                                                                     =
=   Notepad2 - light-weight Scintilla-based text editor for Windows   =
=                                                                     =
=                                                                     =
=                                                   Notepad2 4.2.25   =
=                                      (c) Florian Balmer 2004-2011   =
=                                       http://www.flos-freeware.ch   =
=                                                                     =
=                                                                     =
=======================================================================


The Notepad2 Source Code

  This package contains the full source code of Notepad2 4.2.25 for
  Windows. Project files for Visual C++ 7.0 are included. Chances are
  that Notepad2 can be rebuilt with other development tools, including
  the free Visual C++ Express Edition, but I haven't tested this.


Rebuilding from the Source Code

  Notepad2 is based on Scintilla 5.7 and Lexilla 5.6 [1].

  [1] http://www.scintilla.org

  The Scintilla core (in the "scintilla" subdirectory) and the lexer
  library (in the "lexilla" subdirectory) are included in this source
  tree. Both are built as static libraries before notepad2.exe.

  Lexilla ships many lexers that Notepad2 does not use. Run
  "node resources/tools/tools.js lexlink" to comment out the unused
  modules in "lexilla/src/Lexilla.cxx" before linking.


Creating a Compact Executable Program File

  Linking to the system CRT slightly improves disk footprint, memory
  usage and startup because the pages for the system CRT are already
  loaded and shared in memory. To achieve this, the release version of
  notepad2.exe is built using the Windows Driver Kit (WDK) 7.1.0 tools,
  available as a free download from Microsoft. The appropriate build
  scripts can be found in the "wdkbuild" subdirectory. Set %WDKBASEDIR%
  to the directory of the WDK tools on your system.


How to add or modify Syntax Schemes

  The Scintilla documentation has an overview of syntax highlighting,
  and how to write your own lexing module, in case the language you
  would like to add is not currently supported by Scintilla.

  Add your own lexer data structs to the global pLexArray (Styles.c),
  then adjust NUMLEXERS (Styles.h) to the new total number of syntax
  schemes. Add the "lexilla/lexers/Lex*.cxx" file required for your
  language to "lexilla/Lexilla.vcxproj". Ensure the new module is
  registered (in "lexilla/src/Lexilla.cxx") by running
  "node resources/tools/tools.js lexlink", which keeps only the lexers
  listed in "resources/tools/lib/lexlink.js".

  A lexer that is not part of Lexilla (such as the bundled AutoHotkey
  lexer) can be registered at startup with AddStaticLexerModule(); see
  "src/ScintillaBridge.cpp" and "lexilla/lexers/LexAHK.cxx".


Copyright

  See License.txt for details about distribution and modification.

  If you have any comments or questions, please drop me a note:
  florian.balmer@gmail.com

  (c) Florian Balmer 2004-2011
  http://www.flos-freeware.ch

###
