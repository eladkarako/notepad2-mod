// Notepad2 custom lexer identifiers
/** @file Notepad2Lexers.h
 ** Identifiers for lexers that are maintained by Notepad2 rather than Lexilla.
 **
 ** The AutoHotkey lexer is a long-standing Notepad2 customization. Lexilla does
 ** not ship an AHK lexer, so its language id and style ids live here and are
 ** shared by the application (src/) and the bundled lexer (lexilla/lexers/).
 **
 ** The numeric values must stay stable: they are stored in user style
 ** configurations (.ini) and compared against Sci_GETLEXER.
 **/

#ifndef NOTEPAD2LEXERS_H
#define NOTEPAD2LEXERS_H

// Language id for the custom AutoHotkey lexer. 200 was the value used by the
// historical Scintilla-bundled AHK lexer and must not change.
#define SCLEX_AHK 200

// AutoHotkey styles (must match the order used by LexAHK.cxx and the theme).
#define SCE_AHK_DEFAULT        0
#define SCE_AHK_COMMENTLINE    1
#define SCE_AHK_COMMENTBLOCK   2
#define SCE_AHK_ESCAPE         3
#define SCE_AHK_SYNOPERATOR    4
#define SCE_AHK_EXPOPERATOR    5
#define SCE_AHK_STRING         6
#define SCE_AHK_NUMBER         7
#define SCE_AHK_IDENTIFIER     8
#define SCE_AHK_VARREF         9
#define SCE_AHK_LABEL         10
#define SCE_AHK_WORD_CF       11
#define SCE_AHK_WORD_CMD      12
#define SCE_AHK_WORD_FN       13
#define SCE_AHK_WORD_DIR      14
#define SCE_AHK_WORD_KB       15
#define SCE_AHK_WORD_VAR      16
#define SCE_AHK_WORD_SP       17
#define SCE_AHK_WORD_UD       18
#define SCE_AHK_VARREFKW      19
#define SCE_AHK_ERROR         20

#endif // NOTEPAD2LEXERS_H
