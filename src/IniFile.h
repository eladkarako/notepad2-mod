/******************************************************************************
*
* Notepad2
*
* IniFile.h
*   Long-path replacement for the profile API
*
* The Windows profile functions (GetPrivateProfileString and friends) cannot
* address a file at or beyond MAX_PATH: they fail with ERROR_PATH_NOT_FOUND
* even when the file exists. These functions read and write the same format
* through PathHelper, so a settings file next to a deeply installed executable
* works. They keep the semantics this application relies on: [section]
* headers, name=value lines, ';' comments, case-insensitive names, trimmed
* values, one pair of surrounding quotes removed on read, and a UTF-16 LE byte
* order mark on write.
*
* See LICENSE for details about distribution and modification.
*
******************************************************************************/

#ifndef NOTEPAD2_INIFILE_H
#define NOTEPAD2_INIFILE_H

#include <windows.h>

// Copy the value of a key. Returns the number of characters copied, excluding
// the terminator; the default is copied (and its length returned) when the key
// is missing. A found but empty value returns 0 and leaves the buffer empty.
UINT IniFile_GetString(LPCWSTR lpFile, LPCWSTR lpSection, LPCWSTR lpName,
                       LPCWSTR lpDefault, LPWSTR lpValue, DWORD cchValue);

// Parse a key as a decimal integer, or return iDefault when it is missing or
// does not start with a number.
UINT IniFile_GetInt(LPCWSTR lpFile, LPCWSTR lpSection, LPCWSTR lpName, int iDefault);

// Copy every name=value pair of a section as consecutive NUL-terminated
// strings followed by an empty string, the format GetPrivateProfileSection
// produces. Returns the number of characters written, excluding the final
// terminator.
DWORD IniFile_GetSection(LPCWSTR lpFile, LPCWSTR lpSection, LPWSTR lpBuffer, DWORD cchBuffer);

// Set a key, creating the key and the section when needed. A NULL value
// deletes the key. Existing lines, comments and their order are preserved.
BOOL IniFile_SetString(LPCWSTR lpFile, LPCWSTR lpSection, LPCWSTR lpName, LPCWSTR lpValue);

// Replace the body of a section with the given NUL-separated name=value
// strings. A NULL list deletes the whole section, header included.
BOOL IniFile_SetSection(LPCWSTR lpFile, LPCWSTR lpSection, LPCWSTR lpEntries);

#endif
