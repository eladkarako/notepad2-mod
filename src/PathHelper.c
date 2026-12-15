/******************************************************************************
*
* Notepad2
*
* PathHelper.c
*   Long-path aware wrappers around the Win32 path APIs
*
* See LICENSE for details about distribution and modification.
*
******************************************************************************/

#include <windows.h>
#include <string.h>
#include "PathHelper.h"


// Copy a string into a fixed-size buffer, truncating safely when the source
// does not fit. Returns TRUE when the whole string fit.
static BOOL PathCopyString(LPCWSTR lpSrc, LPWSTR lpDst, DWORD cchDst)
{
  int cchSrc = lstrlenW(lpSrc);

  if (cchDst == 0)
    return FALSE;

  if ((DWORD)cchSrc + 1 > cchDst) {
    memcpy(lpDst, lpSrc, (cchDst - 1) * sizeof(WCHAR));
    lpDst[cchDst - 1] = L'\0';
    return FALSE;
  }

  memcpy(lpDst, lpSrc, ((size_t)cchSrc + 1) * sizeof(WCHAR));
  return TRUE;
}


//=============================================================================
//
//  PathGetModuleFileName()
//
DWORD PathGetModuleFileName(HMODULE hModule, LPWSTR lpFilename, DWORD cchFilename)
{
  DWORD cch;

  if (lpFilename == NULL || cchFilename == 0)
    return 0;

  cch = GetModuleFileNameW(hModule, lpFilename, cchFilename);
  if (cch == 0)
    return 0;

  // A full buffer means the result was truncated. Retry into a buffer sized
  // for an extended-length path, then copy back as much as the caller allows.
  if (cch >= cchFilename && cchFilename < MAX_PATH_LONG) {
    LPWSTR lpFull = (LPWSTR)HeapAlloc(GetProcessHeap(), 0, MAX_PATH_LONG * sizeof(WCHAR));

    if (lpFull != NULL) {
      DWORD cchFull = GetModuleFileNameW(hModule, lpFull, MAX_PATH_LONG);
      if (cchFull > 0 && cchFull < MAX_PATH_LONG) {
        DWORD cchCopy = (cchFull < cchFilename) ? cchFull : cchFilename - 1;
        memcpy(lpFilename, lpFull, cchCopy * sizeof(WCHAR));
        lpFilename[cchCopy] = L'\0';
        cch = cchCopy;
      }
      HeapFree(GetProcessHeap(), 0, lpFull);
    }
  }

  return cch;
}


//=============================================================================
//
//  PathExpandEnvironmentStrings()
//
void PathExpandEnvironmentStrings(LPWSTR lpSrc, DWORD cchSrc)
{
  DWORD cchNeeded;
  LPWSTR lpExpanded;

  if (lpSrc == NULL || cchSrc == 0)
    return;

  cchNeeded = ExpandEnvironmentStringsW(lpSrc, NULL, 0);
  if (cchNeeded == 0)
    return;

  lpExpanded = (LPWSTR)HeapAlloc(GetProcessHeap(), 0, cchNeeded * sizeof(WCHAR));
  if (lpExpanded == NULL)
    return;

  if (ExpandEnvironmentStringsW(lpSrc, lpExpanded, cchNeeded) != 0)
    lstrcpynW(lpSrc, lpExpanded, (int)cchSrc);

  HeapFree(GetProcessHeap(), 0, lpExpanded);
}


//=============================================================================
//
//  PathCanonicalizeLong()
//
BOOL PathCanonicalizeLong(LPWSTR lpPath, DWORD cchPath)
{
  DWORD cchNeeded;
  LPWSTR lpFull;
  BOOL bResult = FALSE;

  if (lpPath == NULL || cchPath == 0)
    return FALSE;

  cchNeeded = GetFullPathNameW(lpPath, 0, NULL, NULL);
  if (cchNeeded == 0)
    return FALSE;

  lpFull = (LPWSTR)HeapAlloc(GetProcessHeap(), 0, cchNeeded * sizeof(WCHAR));
  if (lpFull == NULL)
    return FALSE;

  if (GetFullPathNameW(lpPath, cchNeeded, lpFull, NULL) != 0) {
    PathCopyString(lpFull, lpPath, cchPath);
    bResult = TRUE;
  }

  HeapFree(GetProcessHeap(), 0, lpFull);
  return bResult;
}


//=============================================================================
//
//  PathToExtendedPath()
//
BOOL PathToExtendedPath(LPCWSTR lpPath, LPWSTR lpBuffer, DWORD cchBuffer)
{
  LPCWSTR pszPrefix;
  LPCWSTR pszTail;
  DWORD cchPrefix;
  DWORD cchTail;
  DWORD cchTotal;

  if (lpPath == NULL || lpBuffer == NULL || cchBuffer == 0)
    return FALSE;

  // Already in extended form.
  if (lpPath[0] == L'\\' && lpPath[1] == L'\\' && lpPath[2] == L'?' && lpPath[3] == L'\\')
    return PathCopyString(lpPath, lpBuffer, cchBuffer);

  // UNC path:  \\server\share  ->  \\?\UNC\server\share
  if (lpPath[0] == L'\\' && lpPath[1] == L'\\') {
    pszPrefix = L"\\\\?\\UNC\\";
    cchPrefix = 8;
    pszTail = lpPath + 2;
  }
  // Drive-qualified path:  C:\dir  ->  \\?\C:\dir
  else if (lpPath[0] != L'\0' && lpPath[1] == L':' &&
           (lpPath[2] == L'\\' || lpPath[2] == L'/')) {
    pszPrefix = L"\\\\?\\";
    cchPrefix = 4;
    pszTail = lpPath;
  }
  // Relative or rooted-without-drive paths cannot be extended safely; callers
  // are expected to canonicalize first.
  else
    return PathCopyString(lpPath, lpBuffer, cchBuffer);

  cchTail = (DWORD)lstrlenW(pszTail);
  cchTotal = cchPrefix + cchTail;

  if (cchTotal + 1 > cchBuffer) {
    if (cchBuffer > 1) {
      DWORD cchCopy = cchBuffer - 1;
      DWORD cchPrefixCopy = (cchPrefix < cchCopy) ? cchPrefix : cchCopy;
      memcpy(lpBuffer, pszPrefix, cchPrefixCopy * sizeof(WCHAR));
      if (cchCopy > cchPrefix)
        memcpy(lpBuffer + cchPrefix, pszTail, (cchCopy - cchPrefix) * sizeof(WCHAR));
    }
    lpBuffer[cchBuffer - 1] = L'\0';
    return FALSE;
  }

  memcpy(lpBuffer, pszPrefix, cchPrefix * sizeof(WCHAR));
  memcpy(lpBuffer + cchPrefix, pszTail, ((size_t)cchTail + 1) * sizeof(WCHAR));
  return TRUE;
}


// TRUE when lpPath starts with a drive or a UNC prefix.
static BOOL PathIsFullyQualified(LPCWSTR lpPath)
{
  return (lpPath[0] == L'\\' && lpPath[1] == L'\\') ||
         (lpPath[0] != L'\0' && lpPath[1] == L':' &&
          (lpPath[2] == L'\\' || lpPath[2] == L'/'));
}

// TRUE when lpDirectory\lpFile exists; the joined path is copied to lpBuffer.
static BOOL PathExistsInDirectory(LPCWSTR lpDirectory, LPCWSTR lpFile,
                                  LPWSTR lpBuffer, DWORD cchBuffer)
{
  DWORD cchPath = (DWORD)lstrlenW(lpDirectory) + (DWORD)lstrlenW(lpFile) + 2;
  LPWSTR lpPath = (LPWSTR)HeapAlloc(GetProcessHeap(), 0, cchPath * sizeof(WCHAR));
  BOOL bExists = FALSE;

  if (lpPath != NULL) {
    if (PathCopyString(lpDirectory, lpPath, cchPath) &&
        PathAppendLong(lpPath, cchPath, lpFile) &&
        PathFileExistsLong(lpPath))
      bExists = PathCopyString(lpPath, lpBuffer, cchBuffer);
    HeapFree(GetProcessHeap(), 0, lpPath);
  }

  return bExists;
}


//=============================================================================
//
//  PathSearchFileLong()
//
BOOL PathSearchFileLong(LPCWSTR lpFile, LPWSTR lpBuffer, DWORD cchBuffer)
{
  LPWSTR lpDirectory;
  LPWSTR lpPathList;
  LPWSTR lpEntry;
  LPWSTR lpNext;
  DWORD cchPathList;
  BOOL bFound = FALSE;

  if (lpFile == NULL || lpBuffer == NULL || cchBuffer == 0 || *lpFile == L'\0')
    return FALSE;

  // A fully qualified name is checked, not searched for.
  if (PathIsFullyQualified(lpFile)) {
    if (!PathFileExistsLong(lpFile))
      return FALSE;
    return PathCopyString(lpFile, lpBuffer, cchBuffer);
  }

  lpDirectory = (LPWSTR)HeapAlloc(GetProcessHeap(), 0, MAX_PATH_LONG * sizeof(WCHAR));
  if (lpDirectory == NULL)
    return FALSE;

  // Same order as SearchPath(): the executable's directory first...
  if (PathGetModuleFileName(NULL, lpDirectory, MAX_PATH_LONG) > 0 &&
      PathRemoveFileSpecLong(lpDirectory, MAX_PATH_LONG))
    bFound = PathExistsInDirectory(lpDirectory, lpFile, lpBuffer, cchBuffer);

  // ...then the current directory...
  if (!bFound && GetCurrentDirectoryW(MAX_PATH_LONG, lpDirectory) > 0)
    bFound = PathExistsInDirectory(lpDirectory, lpFile, lpBuffer, cchBuffer);

  HeapFree(GetProcessHeap(), 0, lpDirectory);
  if (bFound)
    return TRUE;

  // ...and finally every directory on PATH.
  cchPathList = GetEnvironmentVariableW(L"PATH", NULL, 0);
  if (cchPathList == 0)
    return FALSE;

  lpPathList = (LPWSTR)HeapAlloc(GetProcessHeap(), 0, (size_t)cchPathList * sizeof(WCHAR));
  if (lpPathList == NULL)
    return FALSE;

  if (GetEnvironmentVariableW(L"PATH", lpPathList, cchPathList) == 0) {
    HeapFree(GetProcessHeap(), 0, lpPathList);
    return FALSE;
  }

  lpEntry = lpPathList;
  while (*lpEntry != L'\0') {
    int cchEntry;

    lpNext = lpEntry;
    while (*lpNext != L'\0' && *lpNext != L';')
      lpNext++;
    if (*lpNext == L';') {
      *lpNext = L'\0';
      lpNext++;
    }
    else
      lpNext = NULL;

    cchEntry = lstrlenW(lpEntry);
    // PATH entries are allowed to be quoted, for example when they contain a
    // directory with spaces in a batch file.
    if (cchEntry >= 2 && lpEntry[0] == L'"' && lpEntry[cchEntry - 1] == L'"') {
      lpEntry[cchEntry - 1] = L'\0';
      lpEntry++;
      cchEntry -= 2;
    }

    if (cchEntry > 0)
      bFound = PathExistsInDirectory(lpEntry, lpFile, lpBuffer, cchBuffer);
    if (bFound)
      break;

    lpEntry = lpNext;
    if (lpEntry == NULL)
      break;
  }

  HeapFree(GetProcessHeap(), 0, lpPathList);
  return bFound;
}


//=============================================================================
//
//  PathCreateDirectoryTree()
//
BOOL PathCreateDirectoryTree(LPCWSTR lpPath)
{
  LPWSTR lpWork;
  DWORD cch;
  DWORD cchWork;
  DWORD start;
  DWORD i;
  BOOL bResult = TRUE;

  if (lpPath == NULL || *lpPath == L'\0')
    return FALSE;

  cch = (DWORD)lstrlenW(lpPath);
  cchWork = cch + 16;
  lpWork = (LPWSTR)HeapAlloc(GetProcessHeap(), 0, cchWork * sizeof(WCHAR));
  if (lpWork == NULL)
    return FALSE;

  if (!PathToExtendedPath(lpPath, lpWork, cchWork)) {
    HeapFree(GetProcessHeap(), 0, lpWork);
    return FALSE;
  }

  // Only the extended form can be created beyond MAX_PATH. A non-extended
  // path here is relative; fall back to a single CreateDirectoryW call.
  if (lpWork[0] != L'\\' || lpWork[1] != L'\\' || lpWork[2] != L'?' || lpWork[3] != L'\\') {
    if (!CreateDirectoryW(lpWork, NULL)) {
      DWORD dwError = GetLastError();
      bResult = (dwError == ERROR_ALREADY_EXISTS || dwError == ERROR_FILE_EXISTS);
    }
    HeapFree(GetProcessHeap(), 0, lpWork);
    return bResult;
  }

  cchWork = (DWORD)lstrlenW(lpWork);

  // Skip the volume root so we never try to create the root itself.
  if (cchWork > 7 && lpWork[4] == L'U' && lpWork[5] == L'N' && lpWork[6] == L'C' && lpWork[7] == L'\\') {
    // \\?\UNC\server\share\...  -> start after the share component
    i = 8;
    while (lpWork[i] != L'\0' && lpWork[i] != L'\\')
      i++;                                   // end of server
    while (lpWork[i] == L'\\')
      i++;                                   // start of share
    while (lpWork[i] != L'\0' && lpWork[i] != L'\\')
      i++;                                   // end of share
    start = (lpWork[i] == L'\\') ? i + 1 : i;
  }
  else {
    // \\?\C:\...  -> start after the root backslash
    DWORD cchRoot = (DWORD)lstrlenW(L"\\\\?\\C:\\");
    start = (cchWork < cchRoot) ? cchWork : cchRoot;
  }

  for (i = start; ; i++) {
    if (lpWork[i] == L'\\' || lpWork[i] == L'\0') {
      WCHAR wchSave = lpWork[i];
      lpWork[i] = L'\0';

      if (lpWork[0] != L'\0' && !CreateDirectoryW(lpWork, NULL)) {
        DWORD dwError = GetLastError();
        if (dwError != ERROR_ALREADY_EXISTS && dwError != ERROR_FILE_EXISTS)
          bResult = FALSE;
      }

      lpWork[i] = wchSave;
      if (wchSave == L'\0')
        break;
    }
  }

  HeapFree(GetProcessHeap(), 0, lpWork);
  return bResult;
}


// Index of the last directory separator, or -1 when there is none.
static int PathLastSeparator(LPCWSTR lpPath, int cch)
{
  int i;
  for (i = cch - 1; i >= 0; i--) {
    if (lpPath[i] == L'\\' || lpPath[i] == L'/')
      return i;
  }
  return -1;
}


//=============================================================================
//
//  PathAppendLong()
//
BOOL PathAppendLong(LPWSTR lpPath, DWORD cchPath, LPCWSTR lpMore)
{
  int cchPathLen;
  int cchMoreLen;
  BOOL bNeedSeparator;
  DWORD cchTotal;

  if (lpPath == NULL || lpMore == NULL || cchPath == 0)
    return FALSE;

  cchPathLen = lstrlenW(lpPath);
  cchMoreLen = lstrlenW(lpMore);
  bNeedSeparator = (cchPathLen > 0 &&
                    lpPath[cchPathLen - 1] != L'\\' && lpPath[cchPathLen - 1] != L'/' &&
                    lpMore[0] != L'\\' && lpMore[0] != L'/');

  cchTotal = (DWORD)cchPathLen + (bNeedSeparator ? 1 : 0) + (DWORD)cchMoreLen;

  if (cchTotal + 1 > cchPath) {
    if (bNeedSeparator && (DWORD)cchPathLen + 1 < cchPath)
      lpPath[cchPathLen++] = L'\\';
    if ((DWORD)cchPathLen + 1 < cchPath)
      lstrcpynW(lpPath + cchPathLen, lpMore, (int)(cchPath - cchPathLen));
    return FALSE;
  }

  if (bNeedSeparator)
    lpPath[cchPathLen++] = L'\\';
  memcpy(lpPath + cchPathLen, lpMore, ((size_t)cchMoreLen + 1) * sizeof(WCHAR));
  return TRUE;
}


//=============================================================================
//
//  PathRemoveFileSpecLong()
//
BOOL PathRemoveFileSpecLong(LPWSTR lpPath, DWORD cchPath)
{
  int cch;
  int i;

  if (lpPath == NULL || cchPath == 0)
    return FALSE;

  cch = lstrlenW(lpPath);

  // Skip trailing separators so "C:\dir\" loses "dir".
  i = cch;
  while (i > 0 && (lpPath[i - 1] == L'\\' || lpPath[i - 1] == L'/'))
    i--;
  // Skip the file name.
  while (i > 0 && lpPath[i - 1] != L'\\' && lpPath[i - 1] != L'/')
    i--;
  // Drop the separator that preceded the name.
  while (i > 0 && (lpPath[i - 1] == L'\\' || lpPath[i - 1] == L'/'))
    i--;

  if (i == cch)
    return FALSE;

  lpPath[i] = L'\0';
  return TRUE;
}


//=============================================================================
//
//  PathRenameExtensionLong()
//
BOOL PathRenameExtensionLong(LPWSTR lpPath, DWORD cchPath, LPCWSTR lpExtension)
{
  int cch;
  int iSep;
  int iDot;
  DWORD cchExt;

  if (lpPath == NULL || lpExtension == NULL || cchPath == 0)
    return FALSE;

  cch = lstrlenW(lpPath);
  iSep = PathLastSeparator(lpPath, cch);

  // Find the last dot after the last separator.
  for (iDot = cch - 1; iDot > iSep; iDot--) {
    if (lpPath[iDot] == L'.')
      break;
  }
  if (iDot <= iSep)
    iDot = cch;  // no extension, append

  cchExt = (DWORD)lstrlenW(lpExtension);

  if ((DWORD)iDot + cchExt + 1 > cchPath) {
    lpPath[iDot] = L'\0';
    return FALSE;
  }

  memcpy(lpPath + iDot, lpExtension, ((size_t)cchExt + 1) * sizeof(WCHAR));
  return TRUE;
}


// Return a path suitable for passing to a Win32 file API. Short paths are
// returned unchanged; long paths are converted to extended-length form in
// lpBuffer. Returns lpPath when the conversion is not possible.
static LPCWSTR PathApiPath(LPCWSTR lpPath, LPWSTR lpBuffer, DWORD cchBuffer)
{
  if (lpPath == NULL)
    return NULL;

  // Below MAX_PATH the classic form is fine; only longer paths need \\?\.
  if (lstrlenW(lpPath) < MAX_PATH)  // check:allow max-path
    return lpPath;

  PathToExtendedPath(lpPath, lpBuffer, cchBuffer);
  return lpBuffer;
}


//=============================================================================
//
//  PathCreateFile()
//
HANDLE PathCreateFile(LPCWSTR lpPath, DWORD dwDesiredAccess, DWORD dwShareMode,
                      LPSECURITY_ATTRIBUTES lpSecurityAttributes,
                      DWORD dwCreationDisposition, DWORD dwFlagsAndAttributes,
                      HANDLE hTemplateFile)
{
  WCHAR tchPath[MAX_PATH_LONG];
  LPCWSTR pszPath = PathApiPath(lpPath, tchPath, MAX_PATH_LONG);

  return CreateFileW(pszPath, dwDesiredAccess, dwShareMode, lpSecurityAttributes,
                     dwCreationDisposition, dwFlagsAndAttributes, hTemplateFile);
}


//=============================================================================
//
//  PathGetFileAttributes()
//
DWORD PathGetFileAttributes(LPCWSTR lpPath)
{
  WCHAR tchPath[MAX_PATH_LONG];
  LPCWSTR pszPath = PathApiPath(lpPath, tchPath, MAX_PATH_LONG);

  return GetFileAttributesW(pszPath);
}


//=============================================================================
//
//  PathSetFileAttributes()
//
BOOL PathSetFileAttributes(LPCWSTR lpPath, DWORD dwAttributes)
{
  WCHAR tchPath[MAX_PATH_LONG];
  LPCWSTR pszPath = PathApiPath(lpPath, tchPath, MAX_PATH_LONG);

  return SetFileAttributesW(pszPath, dwAttributes);
}


//=============================================================================
//
//  PathFileExistsLong()
//
BOOL PathFileExistsLong(LPCWSTR lpPath)
{
  return PathGetFileAttributes(lpPath) != INVALID_FILE_ATTRIBUTES;
}


//=============================================================================
//
//  PathFindFirstFile()
//
HANDLE PathFindFirstFile(LPCWSTR lpPath, LPWIN32_FIND_DATAW lpFindFileData)
{
  WCHAR tchPath[MAX_PATH_LONG];
  LPCWSTR pszPath = PathApiPath(lpPath, tchPath, MAX_PATH_LONG);

  return FindFirstFileW(pszPath, lpFindFileData);
}


//=============================================================================
//
//  PathFromExtendedPath()
//
void PathFromExtendedPath(LPWSTR lpPath)
{
  if (lpPath == NULL)
    return;

  if (lpPath[0] != L'\\' || lpPath[1] != L'\\' || lpPath[2] != L'?' || lpPath[3] != L'\\')
    return;

  // \\?\UNC\server\share  ->  \\server\share
  if (lpPath[4] == L'U' && lpPath[5] == L'N' && lpPath[6] == L'C' && lpPath[7] == L'\\') {
    memmove(lpPath + 2, lpPath + 8, ((size_t)lstrlenW(lpPath + 8) + 1) * sizeof(WCHAR));
    lpPath[0] = L'\\';
    lpPath[1] = L'\\';
  }
  // \\?\C:\dir  ->  C:\dir
  else {
    memmove(lpPath, lpPath + 4, ((size_t)lstrlenW(lpPath + 4) + 1) * sizeof(WCHAR));
  }
}
