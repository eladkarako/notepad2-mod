/******************************************************************************
*
* Notepad2
*
* IniFile.c
*   Long-path replacement for the profile API
*
* The Windows profile functions fail on a path at or beyond MAX_PATH with
* ERROR_PATH_NOT_FOUND, even when the file exists, so a settings file next to a
* deeply installed executable could not be read or written. This module parses
* the same format through PathHelper and reproduces the behaviour the
* application depends on:
*
*   - [section] headers, name=value lines and ';' comments;
*   - section and key names compared case-insensitively;
*   - spaces around names and values ignored, one pair of surrounding quotes
*     removed when a value is read;
*   - a missing key returns the default;
*   - writes update the value in place, add a key at the end of its section or
*     append a new section, and leave every other line untouched;
*   - the file is written as UTF-16 LE with a byte order mark and CRLF line
*     endings, like the profile API does for a Unicode file;
*   - UTF-16 LE and UTF-8 with a byte order mark are read; anything else is
*     read as ANSI.
*
* See LICENSE for details about distribution and modification.
*
******************************************************************************/

#include <windows.h>
#include <string.h>
#include "IniFile.h"
#include "PathHelper.h"

// A settings or style file is a few kilobytes; anything this large is not one.
#define INI_MAX_BYTES (32u * 1024u * 1024u)

typedef struct {
  LPWSTR *pszLines;
  int     cLines;
  int     cCapacity;
} INI_LINES;


//=============================================================================
//
//  Line list
//
static void IniFreeLines(INI_LINES *pLines)
{
  int i;

  for (i = 0; i < pLines->cLines; i++)
    HeapFree(GetProcessHeap(), 0, pLines->pszLines[i]);
  HeapFree(GetProcessHeap(), 0, pLines->pszLines);
  pLines->pszLines = NULL;
  pLines->cLines = 0;
  pLines->cCapacity = 0;
}

static BOOL IniReserve(INI_LINES *pLines, int cNeeded)
{
  int cCapacity;
  LPWSTR *pszLines;

  if (cNeeded <= pLines->cCapacity)
    return TRUE;

  cCapacity = (pLines->cCapacity > 0) ? pLines->cCapacity : 32;
  while (cCapacity < cNeeded)
    cCapacity *= 2;

  if (pLines->pszLines == NULL)
    pszLines = (LPWSTR *)HeapAlloc(GetProcessHeap(), 0,
                                   (size_t)cCapacity * sizeof(LPWSTR));
  else
    pszLines = (LPWSTR *)HeapReAlloc(GetProcessHeap(), 0, pLines->pszLines,
                                     (size_t)cCapacity * sizeof(LPWSTR));
  if (pszLines == NULL)
    return FALSE;

  pLines->pszLines = pszLines;
  pLines->cCapacity = cCapacity;
  return TRUE;
}

static LPWSTR IniDuplicateString(LPCWSTR lpText)
{
  int cchText = lstrlenW(lpText);
  LPWSTR lpCopy = (LPWSTR)HeapAlloc(GetProcessHeap(), 0,
                                    ((size_t)cchText + 1) * sizeof(WCHAR));

  if (lpCopy != NULL)
    memcpy(lpCopy, lpText, ((size_t)cchText + 1) * sizeof(WCHAR));
  return lpCopy;
}

static BOOL IniInsertLine(INI_LINES *pLines, int iIndex, LPCWSTR lpText)
{
  LPWSTR lpCopy;

  if (iIndex < 0)
    iIndex = 0;
  if (iIndex > pLines->cLines)
    iIndex = pLines->cLines;

  if (!IniReserve(pLines, pLines->cLines + 1))
    return FALSE;

  lpCopy = IniDuplicateString(lpText);
  if (lpCopy == NULL)
    return FALSE;

  memmove(&pLines->pszLines[iIndex + 1], &pLines->pszLines[iIndex],
          (size_t)(pLines->cLines - iIndex) * sizeof(LPWSTR));
  pLines->pszLines[iIndex] = lpCopy;
  pLines->cLines++;
  return TRUE;
}

static void IniRemoveLine(INI_LINES *pLines, int iIndex)
{
  if (iIndex < 0 || iIndex >= pLines->cLines)
    return;

  HeapFree(GetProcessHeap(), 0, pLines->pszLines[iIndex]);
  memmove(&pLines->pszLines[iIndex], &pLines->pszLines[iIndex + 1],
          (size_t)(pLines->cLines - iIndex - 1) * sizeof(LPWSTR));
  pLines->cLines--;
}

static BOOL IniReplaceLine(INI_LINES *pLines, int iIndex, LPCWSTR lpText)
{
  LPWSTR lpCopy = IniDuplicateString(lpText);

  if (lpCopy == NULL)
    return FALSE;

  HeapFree(GetProcessHeap(), 0, pLines->pszLines[iIndex]);
  pLines->pszLines[iIndex] = lpCopy;
  return TRUE;
}


//=============================================================================
//
//  Reading and writing the file
//
static BOOL IniDecodeText(LPBYTE lpData, DWORD cbData, LPWSTR *lpszText)
{
  LPWSTR lpText = NULL;
  int cchText;

  *lpszText = NULL;

  if (cbData >= 2 && lpData[0] == 0xFF && lpData[1] == 0xFE) {
    cchText = (int)((cbData - 2) / sizeof(WCHAR));
    lpText = (LPWSTR)HeapAlloc(GetProcessHeap(), 0,
                               ((size_t)cchText + 1) * sizeof(WCHAR));
    if (lpText != NULL) {
      memcpy(lpText, lpData + 2, (size_t)cchText * sizeof(WCHAR));
      lpText[cchText] = L'\0';
    }
  }

  else {
    UINT uCodePage;
    LPBYTE lpBytes;
    int cbBytes;

    if (cbData >= 3 && lpData[0] == 0xEF && lpData[1] == 0xBB && lpData[2] == 0xBF) {
      uCodePage = CP_UTF8;
      lpBytes = lpData + 3;
      cbBytes = (int)(cbData - 3);
    }
    else {
      uCodePage = CP_ACP;
      lpBytes = lpData;
      cbBytes = (int)cbData;
    }

    cchText = MultiByteToWideChar(uCodePage, 0, (LPCSTR)lpBytes, cbBytes, NULL, 0);
    if (cchText > 0 || cbBytes == 0) {
      lpText = (LPWSTR)HeapAlloc(GetProcessHeap(), 0,
                                 ((size_t)cchText + 1) * sizeof(WCHAR));
      if (lpText != NULL) {
        if (cchText > 0)
          MultiByteToWideChar(uCodePage, 0, (LPCSTR)lpBytes, cbBytes, lpText, cchText);
        lpText[cchText] = L'\0';
      }
    }
  }

  *lpszText = lpText;
  return lpText != NULL;
}

// Split the decoded text into lines, dropping CR and LF.
static BOOL IniSplitLines(INI_LINES *pLines, LPWSTR lpText)
{
  LPWSTR p = lpText;

  while (*p != L'\0') {
    LPWSTR q = p;
    BOOL bInserted;

    while (*q != L'\0' && *q != L'\n')
      q++;

    if (*q == L'\n') {
      *q = L'\0';
      if (q > p && q[-1] == L'\r')
        q[-1] = L'\0';
      bInserted = IniInsertLine(pLines, pLines->cLines, p);
      p = q + 1;
    }
    else {
      bInserted = IniInsertLine(pLines, pLines->cLines, p);
      p = q;
    }

    if (!bInserted)
      return FALSE;
  }

  return TRUE;
}

// Load a file into lines. A missing file is an empty document; only a real
// read error fails.
static BOOL IniLoad(LPCWSTR lpFile, INI_LINES *pLines)
{
  HANDLE hFile;
  DWORD cbSize;
  DWORD cbRead;
  LPBYTE lpData;
  LPWSTR lpText;
  BOOL bResult = FALSE;

  ZeroMemory(pLines, sizeof(INI_LINES));

  hFile = PathCreateFile(lpFile, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                         NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
  if (hFile == INVALID_HANDLE_VALUE) {
    DWORD dwError = GetLastError();
    return (dwError == ERROR_FILE_NOT_FOUND || dwError == ERROR_PATH_NOT_FOUND);
  }

  cbSize = GetFileSize(hFile, NULL);
  if (cbSize == INVALID_FILE_SIZE || cbSize > INI_MAX_BYTES) {
    CloseHandle(hFile);
    return FALSE;
  }

  lpData = (LPBYTE)HeapAlloc(GetProcessHeap(), 0, (size_t)cbSize + 2);
  if (lpData == NULL) {
    CloseHandle(hFile);
    return FALSE;
  }

  if (cbSize > 0 &&
      (!ReadFile(hFile, lpData, cbSize, &cbRead, NULL) || cbRead != cbSize)) {
    HeapFree(GetProcessHeap(), 0, lpData);
    CloseHandle(hFile);
    return FALSE;
  }
  CloseHandle(hFile);

  if (IniDecodeText(lpData, cbSize, &lpText)) {
    bResult = IniSplitLines(pLines, lpText);
    HeapFree(GetProcessHeap(), 0, lpText);
  }

  HeapFree(GetProcessHeap(), 0, lpData);

  if (!bResult)
    IniFreeLines(pLines);
  return bResult;
}

static BOOL IniSave(LPCWSTR lpFile, const INI_LINES *pLines)
{
  HANDLE hFile;
  LPWSTR lpText;
  DWORD cchTotal;
  DWORD cchWritten;
  DWORD written;
  int i;
  BOOL bResult;

  cchTotal = 1;  // byte order mark
  for (i = 0; i < pLines->cLines; i++)
    cchTotal += (DWORD)lstrlenW(pLines->pszLines[i]) + 2;

  lpText = (LPWSTR)HeapAlloc(GetProcessHeap(), 0, (size_t)cchTotal * sizeof(WCHAR));
  if (lpText == NULL)
    return FALSE;

  lpText[0] = 0xFEFF;
  cchWritten = 1;
  for (i = 0; i < pLines->cLines; i++) {
    DWORD cchLine = (DWORD)lstrlenW(pLines->pszLines[i]);
    memcpy(lpText + cchWritten, pLines->pszLines[i], (size_t)cchLine * sizeof(WCHAR));
    cchWritten += cchLine;
    lpText[cchWritten++] = L'\r';
    lpText[cchWritten++] = L'\n';
  }

  hFile = PathCreateFile(lpFile, GENERIC_WRITE, FILE_SHARE_READ,
                         NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
  bResult = (hFile != INVALID_HANDLE_VALUE) &&
            WriteFile(hFile, lpText, cchWritten * sizeof(WCHAR), &written, NULL) &&
            written == cchWritten * sizeof(WCHAR);

  if (hFile != INVALID_HANDLE_VALUE)
    CloseHandle(hFile);
  HeapFree(GetProcessHeap(), 0, lpText);
  return bResult;
}


//=============================================================================
//
//  Line syntax
//
static BOOL IniIsSpace(WCHAR wch)
{
  return (wch == L' ' || wch == L'\t');
}

static LPCWSTR IniSkipSpace(LPCWSTR lpText)
{
  while (IniIsSpace(*lpText))
    lpText++;
  return lpText;
}

static BOOL IniEqualsNoCase(LPCWSTR lpText, int cchText, LPCWSTR lpOther)
{
  return CompareStringOrdinal(lpText, cchText, lpOther, -1, TRUE) == CSTR_EQUAL;
}

// "[name]" with optional surrounding spaces. Everything after ']' is ignored.
static BOOL IniParseSection(LPCWSTR lpLine, LPCWSTR *lpszName, int *pcchName)
{
  LPCWSTR p = IniSkipSpace(lpLine);
  LPCWSTR pEnd;
  int cchName;

  if (*p != L'[')
    return FALSE;

  p++;
  pEnd = p;
  while (*pEnd != L'\0' && *pEnd != L']')
    pEnd++;
  if (*pEnd != L']')
    return FALSE;

  cchName = (int)(pEnd - p);
  while (cchName > 0 && IniIsSpace(p[cchName - 1]))
    cchName--;
  while (cchName > 0 && IniIsSpace(*p)) {
    p++;
    cchName--;
  }

  *lpszName = p;
  *pcchName = cchName;
  return TRUE;
}

// "name=value" with spaces trimmed from both ends. Comment, blank and section
// lines are not keys.
static BOOL IniParseKey(LPCWSTR lpLine, LPCWSTR *lpszName, int *pcchName,
                        LPCWSTR *lpszValue, int *pcchValue)
{
  LPCWSTR p = IniSkipSpace(lpLine);
  LPCWSTR pEquals;
  LPCWSTR pValue;
  int cchName;
  int cchValue;

  if (*p == L'\0' || *p == L';' || *p == L'[')
    return FALSE;

  pEquals = p;
  while (*pEquals != L'\0' && *pEquals != L'=')
    pEquals++;
  if (*pEquals != L'=')
    return FALSE;

  cchName = (int)(pEquals - p);
  while (cchName > 0 && IniIsSpace(p[cchName - 1]))
    cchName--;
  if (cchName == 0)
    return FALSE;

  pValue = IniSkipSpace(pEquals + 1);
  cchValue = lstrlenW(pValue);
  while (cchValue > 0 && IniIsSpace(pValue[cchValue - 1]))
    cchValue--;

  *lpszName = p;
  *pcchName = cchName;
  *lpszValue = pValue;
  *pcchValue = cchValue;
  return TRUE;
}

// A value wrapped in one pair of double quotes is returned without them.
static void IniUnquoteValue(LPCWSTR *lpszValue, int *pcchValue)
{
  if (*pcchValue >= 2 && (*lpszValue)[0] == L'"' && (*lpszValue)[*pcchValue - 1] == L'"') {
    (*lpszValue)++;
    *pcchValue -= 2;
  }
}

// Find the header of a section and the index of the next header (or the end).
static BOOL IniFindSection(const INI_LINES *pLines, LPCWSTR lpSection,
                           int *piStart, int *piEnd)
{
  int i;
  int iStart = -1;

  for (i = 0; i < pLines->cLines; i++) {
    LPCWSTR lpszName;
    int cchName;

    if (!IniParseSection(pLines->pszLines[i], &lpszName, &cchName))
      continue;

    if (iStart >= 0) {
      *piStart = iStart;
      *piEnd = i;
      return TRUE;
    }

    if (IniEqualsNoCase(lpszName, cchName, lpSection))
      iStart = i;
  }

  if (iStart >= 0) {
    *piStart = iStart;
    *piEnd = pLines->cLines;
    return TRUE;
  }

  return FALSE;
}

static UINT IniCopyValue(LPCWSTR lpValue, int cchValue, LPWSTR lpBuffer, DWORD cchBuffer)
{
  if (lpBuffer == NULL || cchBuffer == 0)
    return 0;

  if ((DWORD)cchValue + 1 > cchBuffer)
    cchValue = (int)cchBuffer - 1;

  if (cchValue > 0)
    memcpy(lpBuffer, lpValue, (size_t)cchValue * sizeof(WCHAR));
  lpBuffer[cchValue] = L'\0';
  return (UINT)cchValue;
}


//=============================================================================
//
//  IniFile_GetString()
//
UINT IniFile_GetString(LPCWSTR lpFile, LPCWSTR lpSection, LPCWSTR lpName,
                       LPCWSTR lpDefault, LPWSTR lpValue, DWORD cchValueMax)
{
  INI_LINES lines;
  int iStart, iEnd, i;
  BOOL bFound = FALSE;
  UINT uResult = 0;

  if (lpDefault == NULL)
    lpDefault = L"";

  if (!IniLoad(lpFile, &lines))
    return IniCopyValue(lpDefault, lstrlenW(lpDefault), lpValue, cchValueMax);

  if (IniFindSection(&lines, lpSection, &iStart, &iEnd)) {
    for (i = iStart + 1; i < iEnd; i++) {
      LPCWSTR lpszName, lpszValue;
      int cchName, cchValue;

      if (!IniParseKey(lines.pszLines[i], &lpszName, &cchName, &lpszValue, &cchValue))
        continue;
      if (!IniEqualsNoCase(lpszName, cchName, lpName))
        continue;

      IniUnquoteValue(&lpszValue, &cchValue);
      uResult = IniCopyValue(lpszValue, cchValue, lpValue, cchValueMax);
      bFound = TRUE;
      break;
    }
  }

  IniFreeLines(&lines);

  if (!bFound)
    uResult = IniCopyValue(lpDefault, lstrlenW(lpDefault), lpValue, cchValueMax);

  return uResult;
}


//=============================================================================
//
//  IniFile_GetInt()
//
UINT IniFile_GetInt(LPCWSTR lpFile, LPCWSTR lpSection, LPCWSTR lpName, int iDefault)
{
  WCHAR tchValue[64];
  LPCWSTR p;
  BOOL bNegative = FALSE;
  BOOL bDigits = FALSE;
  int iValue = 0;

  IniFile_GetString(lpFile, lpSection, lpName, L"", tchValue,
                    (DWORD)(sizeof(tchValue) / sizeof(tchValue[0])));

  p = IniSkipSpace(tchValue);
  if (*p == L'-') {
    bNegative = TRUE;
    p++;
  }
  else if (*p == L'+')
    p++;

  while (*p >= L'0' && *p <= L'9') {
    iValue = iValue * 10 + (*p - L'0');
    bDigits = TRUE;
    p++;
  }

  if (!bDigits)
    return (UINT)iDefault;

  return (UINT)(bNegative ? -iValue : iValue);
}


//=============================================================================
//
//  IniFile_GetSection()
//
DWORD IniFile_GetSection(LPCWSTR lpFile, LPCWSTR lpSection, LPWSTR lpBuffer, DWORD cchBuffer)
{
  INI_LINES lines;
  DWORD cchUsed = 0;
  int iStart, iEnd, i;

  if (lpBuffer == NULL || cchBuffer == 0)
    return 0;

  lpBuffer[0] = L'\0';

  if (!IniLoad(lpFile, &lines))
    return 0;

  if (IniFindSection(&lines, lpSection, &iStart, &iEnd)) {
    for (i = iStart + 1; i < iEnd; i++) {
      LPCWSTR lpszName, lpszValue;
      int cchName, cchValue;
      DWORD cchEntry;

      if (!IniParseKey(lines.pszLines[i], &lpszName, &cchName, &lpszValue, &cchValue))
        continue;

      cchEntry = (DWORD)cchName + 1 + (DWORD)cchValue;
      if (cchUsed + cchEntry + 2 > cchBuffer)
        break;

      memcpy(lpBuffer + cchUsed, lpszName, (size_t)cchName * sizeof(WCHAR));
      cchUsed += (DWORD)cchName;
      lpBuffer[cchUsed++] = L'=';
      memcpy(lpBuffer + cchUsed, lpszValue, (size_t)cchValue * sizeof(WCHAR));
      cchUsed += (DWORD)cchValue;
      lpBuffer[cchUsed++] = L'\0';
    }
  }

  lpBuffer[cchUsed] = L'\0';
  IniFreeLines(&lines);
  return cchUsed;
}


//=============================================================================
//
//  IniFile_SetString()
//
static LPWSTR IniBuildLine(LPCWSTR lpPrefix, int cchPrefix, LPCWSTR lpValue)
{
  int cchValue = lstrlenW(lpValue);
  LPWSTR lpLine = (LPWSTR)HeapAlloc(GetProcessHeap(), 0,
                                    ((size_t)cchPrefix + (size_t)cchValue + 1) * sizeof(WCHAR));

  if (lpLine != NULL) {
    memcpy(lpLine, lpPrefix, (size_t)cchPrefix * sizeof(WCHAR));
    memcpy(lpLine + cchPrefix, lpValue, ((size_t)cchValue + 1) * sizeof(WCHAR));
  }
  return lpLine;
}

BOOL IniFile_SetString(LPCWSTR lpFile, LPCWSTR lpSection, LPCWSTR lpName, LPCWSTR lpValue)
{
  INI_LINES lines;
  int iStart, iEnd, i;
  BOOL bChanged = FALSE;
  BOOL bOk = TRUE;

  if (!IniLoad(lpFile, &lines))
    return FALSE;

  if (IniFindSection(&lines, lpSection, &iStart, &iEnd)) {
    int iKey = -1;

    for (i = iStart + 1; i < iEnd; i++) {
      LPCWSTR lpszName, lpszValue;
      int cchName, cchValue;

      if (!IniParseKey(lines.pszLines[i], &lpszName, &cchName, &lpszValue, &cchValue))
        continue;
      if (IniEqualsNoCase(lpszName, cchName, lpName)) {
        iKey = i;
        break;
      }
    }

    if (iKey >= 0) {
      if (lpValue == NULL) {
        IniRemoveLine(&lines, iKey);
        bChanged = TRUE;
      }
      else {
        // Keep the name as it is spelled in the file, replace the value.
        LPCWSTR lpLine = lines.pszLines[iKey];
        LPCWSTR pEquals = lpLine;
        LPWSTR lpNew;

        while (*pEquals != L'\0' && *pEquals != L'=')
          pEquals++;

        lpNew = IniBuildLine(lpLine, (int)(pEquals - lpLine) + 1, lpValue);
        if (lpNew == NULL)
          bOk = FALSE;
        else {
          bChanged = IniReplaceLine(&lines, iKey, lpNew);
          bOk = bChanged;
          HeapFree(GetProcessHeap(), 0, lpNew);
        }
      }
    }

    else if (lpValue != NULL) {
      // Append after the last key of the section, before comments and blanks.
      int iInsert = iStart + 1;
      int cchName = lstrlenW(lpName);
      int cchValue = lstrlenW(lpValue);
      LPWSTR lpNew;

      for (i = iEnd - 1; i > iStart; i--) {
        LPCWSTR lpszName, lpszValue;
        int cchKey, cchKeyValue;

        if (IniParseKey(lines.pszLines[i], &lpszName, &cchKey, &lpszValue, &cchKeyValue)) {
          iInsert = i + 1;
          break;
        }
      }

      lpNew = (LPWSTR)HeapAlloc(GetProcessHeap(), 0,
                                ((size_t)cchName + (size_t)cchValue + 2) * sizeof(WCHAR));
      if (lpNew == NULL)
        bOk = FALSE;
      else {
        memcpy(lpNew, lpName, (size_t)cchName * sizeof(WCHAR));
        lpNew[cchName] = L'=';
        memcpy(lpNew + cchName + 1, lpValue, ((size_t)cchValue + 1) * sizeof(WCHAR));
        bChanged = IniInsertLine(&lines, iInsert, lpNew);
        bOk = bChanged;
        HeapFree(GetProcessHeap(), 0, lpNew);
      }
    }
  }

  else if (lpValue != NULL) {
    int cchSection = lstrlenW(lpSection);
    int cchName = lstrlenW(lpName);
    int cchValue = lstrlenW(lpValue);
    LPWSTR lpHeader = (LPWSTR)HeapAlloc(GetProcessHeap(), 0,
                                        ((size_t)cchSection + 3) * sizeof(WCHAR));
    LPWSTR lpLine = (LPWSTR)HeapAlloc(GetProcessHeap(), 0,
                                      ((size_t)cchName + (size_t)cchValue + 2) * sizeof(WCHAR));

    if (lpHeader == NULL || lpLine == NULL)
      bOk = FALSE;
    else {
      lpHeader[0] = L'[';
      memcpy(lpHeader + 1, lpSection, (size_t)cchSection * sizeof(WCHAR));
      lpHeader[cchSection + 1] = L']';
      lpHeader[cchSection + 2] = L'\0';

      memcpy(lpLine, lpName, (size_t)cchName * sizeof(WCHAR));
      lpLine[cchName] = L'=';
      memcpy(lpLine + cchName + 1, lpValue, ((size_t)cchValue + 1) * sizeof(WCHAR));

      bChanged = IniInsertLine(&lines, lines.cLines, lpHeader) &&
                 IniInsertLine(&lines, lines.cLines, lpLine);
      bOk = bChanged;
    }

    HeapFree(GetProcessHeap(), 0, lpHeader);
    HeapFree(GetProcessHeap(), 0, lpLine);
  }

  if (bOk && bChanged)
    bOk = IniSave(lpFile, &lines);

  IniFreeLines(&lines);
  return bOk;
}


//=============================================================================
//
//  IniFile_SetSection()
//
static BOOL IniInsertEntries(INI_LINES *pLines, int iIndex, LPCWSTR lpEntries)
{
  LPCWSTR p = lpEntries;

  while (*p != L'\0') {
    int cchEntry = lstrlenW(p);

    if (!IniInsertLine(pLines, iIndex, p))
      return FALSE;
    iIndex++;
    p += cchEntry + 1;
  }

  return TRUE;
}

BOOL IniFile_SetSection(LPCWSTR lpFile, LPCWSTR lpSection, LPCWSTR lpEntries)
{
  INI_LINES lines;
  int iStart, iEnd;
  BOOL bChanged = FALSE;
  BOOL bOk = TRUE;

  if (!IniLoad(lpFile, &lines))
    return FALSE;

  if (IniFindSection(&lines, lpSection, &iStart, &iEnd)) {
    // Drop the body, then the header itself when the section is deleted.
    while (iEnd - 1 > iStart) {
      IniRemoveLine(&lines, iStart + 1);
      iEnd--;
      bChanged = TRUE;
    }

    if (lpEntries == NULL) {
      IniRemoveLine(&lines, iStart);
      bChanged = TRUE;
    }
    else {
      bOk = IniInsertEntries(&lines, iStart + 1, lpEntries);
      if (bOk)
        bChanged = TRUE;
    }
  }

  else if (lpEntries != NULL) {
    int cchSection = lstrlenW(lpSection);
    LPWSTR lpHeader = (LPWSTR)HeapAlloc(GetProcessHeap(), 0,
                                        ((size_t)cchSection + 3) * sizeof(WCHAR));

    if (lpHeader == NULL)
      bOk = FALSE;
    else {
      lpHeader[0] = L'[';
      memcpy(lpHeader + 1, lpSection, (size_t)cchSection * sizeof(WCHAR));
      lpHeader[cchSection + 1] = L']';
      lpHeader[cchSection + 2] = L'\0';

      bOk = IniInsertLine(&lines, lines.cLines, lpHeader) &&
            IniInsertEntries(&lines, lines.cLines, lpEntries);
      bChanged = bOk;
      HeapFree(GetProcessHeap(), 0, lpHeader);
    }
  }

  if (bOk && bChanged)
    bOk = IniSave(lpFile, &lines);

  IniFreeLines(&lines);
  return bOk;
}
