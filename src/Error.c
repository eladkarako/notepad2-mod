//=============================================================================
//
//  Error.c
//
//  Thread-local error chain, see Error.h for the rationale.
//
//=============================================================================

#include "Error.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>

typedef struct _ERRORSTATE
{
  DWORD dwCode;
  BOOL  bHasCode;
  int   iCount;
  WCHAR szFrames[NP2_ERROR_CONTEXTS][NP2_ERROR_CONTEXT_MAX];
}
ERRORSTATE;

// The application records errors on the thread that performed the work. The
// file watcher thread has its own chain and never overwrites the UI thread's.
static __declspec(thread) ERRORSTATE g_error;

static void CopyTruncated(LPWSTR pszBuffer,size_t cchBuffer,LPCWSTR pszSource)
{
  if (cchBuffer == 0)
    return;

  wcsncpy_s(pszBuffer,cchBuffer,pszSource ? pszSource : L"",_TRUNCATE);
}

static void PushFrame(LPCWSTR pszMessage)
{
  if (g_error.iCount >= NP2_ERROR_CONTEXTS)
    return;

  CopyTruncated(g_error.szFrames[g_error.iCount],NP2_ERROR_CONTEXT_MAX,pszMessage);
  g_error.iCount++;
}

static void AppendLine(LPWSTR pszBuffer,size_t cchBuffer,size_t *pcchUsed,LPCWSTR pszLine)
{
  if (*pcchUsed > 0) {
    if (*pcchUsed + 1 >= cchBuffer)
      return;
    pszBuffer[(*pcchUsed)++] = L'\n';
    pszBuffer[*pcchUsed] = L'\0';
  }

  wcsncpy_s(pszBuffer + *pcchUsed,cchBuffer - *pcchUsed,pszLine,_TRUNCATE);
  *pcchUsed = wcslen(pszBuffer);
}

// FormatMessage() can fail for unknown codes and for memory pressure. Both
// paths must still produce something printable: the old code passed the
// uninitialised buffer to StrTrim() when allocation failed.
static void FormatWin32Cause(DWORD dwCode,LPWSTR pszBuffer,size_t cchBuffer)
{
  LPWSTR pszMessage = NULL;
  DWORD  cchMessage = FormatMessage(
    FORMAT_MESSAGE_ALLOCATE_BUFFER|FORMAT_MESSAGE_FROM_SYSTEM|FORMAT_MESSAGE_IGNORE_INSERTS,
    NULL,
    dwCode,
    MAKELANGID(LANG_NEUTRAL,SUBLANG_DEFAULT),
    (LPWSTR)&pszMessage,
    0,
    NULL);

  if (cchMessage == 0 || pszMessage == NULL) {
    if (pszMessage != NULL)
      LocalFree(pszMessage);
    _snwprintf_s(pszBuffer,cchBuffer,_TRUNCATE,
      L"Windows error %lu (0x%08lX)",dwCode,dwCode);
    return;
  }

  while (cchMessage > 0 &&
        (pszMessage[cchMessage - 1] == L'\r' ||
         pszMessage[cchMessage - 1] == L'\n' ||
         pszMessage[cchMessage - 1] == L' '  ||
         pszMessage[cchMessage - 1] == L'\t'))
    pszMessage[--cchMessage] = L'\0';

  CopyTruncated(pszBuffer,cchBuffer,pszMessage);
  LocalFree(pszMessage);
}

void Err_Clear(void)
{
  ZeroMemory(&g_error,sizeof(g_error));
}

BOOL Err_Occurred(void)
{
  return g_error.bHasCode || g_error.iCount > 0;
}

DWORD Err_GetCode(void)
{
  return g_error.bHasCode ? g_error.dwCode : 0;
}

void Err_Capture(DWORD dwError)
{
  g_error.dwCode = dwError;
  g_error.bHasCode = TRUE;
}

void Err_CaptureLastError(void)
{
  Err_Capture(GetLastError());
}

void Err_Context(LPCWSTR pszMessage)
{
  PushFrame(pszMessage);
}

void Err_ContextFormat(LPCWSTR pszFormat,...)
{
  WCHAR   szFrame[NP2_ERROR_CONTEXT_MAX];
  va_list args;

  va_start(args,pszFormat);
  _vsnwprintf_s(szFrame,NP2_ERROR_CONTEXT_MAX,_TRUNCATE,pszFormat,args);
  va_end(args);

  PushFrame(szFrame);
}

void Err_ContextLastError(LPCWSTR pszFormat,...)
{
  WCHAR   szFrame[NP2_ERROR_CONTEXT_MAX];
  va_list args;

  va_start(args,pszFormat);
  _vsnwprintf_s(szFrame,NP2_ERROR_CONTEXT_MAX,_TRUNCATE,pszFormat,args);
  va_end(args);

  PushFrame(szFrame);
  Err_CaptureLastError();
}

BOOL Err_Describe(LPWSTR pszBuffer,size_t cchBuffer)
{
  WCHAR  szCause[512];
  size_t cchUsed = 0;
  int    i;

  if (pszBuffer == NULL || cchBuffer == 0)
    return FALSE;

  pszBuffer[0] = L'\0';

  if (!Err_Occurred())
    return FALSE;

  szCause[0] = L'\0';
  if (g_error.bHasCode)
    FormatWin32Cause(g_error.dwCode,szCause,
      sizeof(szCause)/sizeof(szCause[0]));

  for (i = 0; i < g_error.iCount; i++)
    AppendLine(pszBuffer,cchBuffer,&cchUsed,g_error.szFrames[i]);

  if (szCause[0] != L'\0')
    AppendLine(pszBuffer,cchBuffer,&cchUsed,szCause);

  // The previous message box added a full stop after plain sentences.
  if (cchUsed > 0 && cchUsed + 1 < cchBuffer) {
    WCHAR wchLast = pszBuffer[cchUsed - 1];
    if ((wchLast >= L'0' && wchLast <= L'9') ||
        (wchLast >= L'A' && wchLast <= L'Z') ||
        (wchLast >= L'a' && wchLast <= L'z') ||
        wchLast == L'"' || wchLast == L'\'' || wchLast > 127)
    {
      pszBuffer[cchUsed++] = L'.';
      pszBuffer[cchUsed] = L'\0';
    }
  }

  return pszBuffer[0] != L'\0';
}
