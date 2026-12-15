/******************************************************************************
*
*
* Notepad2
*
* ScintillaBridge.cpp
*   C++ glue that registers the Notepad2-owned AutoHotkey lexer with Lexilla.
*
* Scintilla's own static-build entry points (Scintilla_RegisterClasses and
* Scintilla_ReleaseResources) are provided by ScintillaWin.cxx; this file only
* needs to add the custom lexer module that Lexilla does not ship.
*
*
******************************************************************************/

#include <windows.h>

#include "Scintilla.h"
#include "ScintillaTypes.h"
#include "ILexer.h"
#include "Lexilla.h"
#include "LexerModule.h"

// Custom lexer maintained by Notepad2 (see lexilla/lexers/LexAHK.cxx).
extern const Lexilla::LexerModule lmAHK;

extern "C" void Notepad2_RegisterCustomLexers(void) {
  AddStaticLexerModule(&lmAHK);
}
