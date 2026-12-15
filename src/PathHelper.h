/******************************************************************************
*
* Notepad2
*
* PathHelper.h
*   Long-path aware wrappers around the Win32 path APIs
*
* See LICENSE for details about distribution and modification.
*
******************************************************************************/

#ifndef NOTEPAD2_PATHHELPER_H
#define NOTEPAD2_PATHHELPER_H

#include <windows.h>

// Longest path the extended-length ("\\?\") Win32 APIs can address, in
// characters including the terminating null. This replaces MAX_PATH for
// buffers that must hold a complete file system path.
#ifndef MAX_PATH_LONG
#define MAX_PATH_LONG 32767
#endif

// Retrieve the full path of a module. Paths longer than MAX_PATH are returned
// intact when the caller provides a large enough buffer; when the caller
// buffer is too small the result is truncated safely. Returns the number of
// characters written, excluding the terminator, or 0 on failure.
DWORD PathGetModuleFileName(HMODULE hModule, LPWSTR lpFilename, DWORD cchFilename);

// In-place expansion of environment strings. Expands into a temporary heap
// buffer so results longer than the caller buffer are not truncated by an
// intermediate fixed-size buffer.
void PathExpandEnvironmentStrings(LPWSTR lpSrc, DWORD cchSrc);

// Resolve ".", ".." and relative segments, producing an absolute path. Unlike
// the SHLWAPI helper this uses GetFullPathNameW and is not limited to
// MAX_PATH. The result is truncated to the caller buffer size.
BOOL PathCanonicalizeLong(LPWSTR lpPath, DWORD cchPath);

// Convert an absolute path to extended-length form so file APIs can address it
// beyond MAX_PATH: "C:\x" -> "\\?\C:\x" and "\\server\share" ->
// "\\?\UNC\server\share". Relative paths and already-extended paths are copied
// verbatim. Returns TRUE when the whole path fit in lpBuffer.
BOOL PathToExtendedPath(LPCWSTR lpPath, LPWSTR lpBuffer, DWORD cchBuffer);

// Strip an extended-length prefix ("\\?\" or "\\?\UNC\") in place, if present.
void PathFromExtendedPath(LPWSTR lpPath);

// Create every missing directory in lpPath. Works beyond MAX_PATH by creating
// each component through its extended-length form. Returns TRUE when the whole
// tree exists afterwards.
BOOL PathCreateDirectoryTree(LPCWSTR lpPath);

// Append a relative path component, inserting a separator when needed. Not
// limited to MAX_PATH; the result is truncated to cchPath.
BOOL PathAppendLong(LPWSTR lpPath, DWORD cchPath, LPCWSTR lpMore);

// Remove the trailing file name component. Not limited to MAX_PATH.
BOOL PathRemoveFileSpecLong(LPWSTR lpPath, DWORD cchPath);

// Replace (or add) the trailing file extension. lpExtension includes the dot.
BOOL PathRenameExtensionLong(LPWSTR lpPath, DWORD cchPath, LPCWSTR lpExtension);

// Resolve a file name without the MAX_PATH limit of SearchPath(): a fully
// qualified name is only checked for existence, a relative one is looked up
// next to the executable, in the current directory and finally along PATH.
// Returns TRUE and copies the fully qualified path when the file exists.
BOOL PathSearchFileLong(LPCWSTR lpFile, LPWSTR lpBuffer, DWORD cchBuffer);

// File API wrappers that transparently switch to the extended-length form for
// paths at or beyond MAX_PATH, so callers do not have to special-case them.
HANDLE PathCreateFile(LPCWSTR lpPath, DWORD dwDesiredAccess, DWORD dwShareMode,
                      LPSECURITY_ATTRIBUTES lpSecurityAttributes,
                      DWORD dwCreationDisposition, DWORD dwFlagsAndAttributes,
                      HANDLE hTemplateFile);
DWORD  PathGetFileAttributes(LPCWSTR lpPath);
BOOL   PathSetFileAttributes(LPCWSTR lpPath, DWORD dwAttributes);
BOOL   PathFileExistsLong(LPCWSTR lpPath);
HANDLE PathFindFirstFile(LPCWSTR lpPath, LPWIN32_FIND_DATAW lpFindFileData);

#endif
