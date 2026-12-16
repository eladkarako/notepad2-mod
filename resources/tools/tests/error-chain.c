// Error chain unit tests.
//
// exercises the anyhow-style error helper: root cause capture, context
// ordering, unknown error codes, truncation and thread isolation.

// uses: Error.c

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <wchar.h>

#include "Error.h"

#pragma comment(lib, "user32.lib")

#define COUNT_OF(array) (sizeof(array) / sizeof((array)[0]))

static int g_failed = 0;

static void Check(BOOL condition,const WCHAR *what)
{
  if (!condition) {
    wprintf(L"FAIL: %ls\n",what);
    g_failed++;
  }
}

static const WCHAR *Find(const WCHAR *haystack,const WCHAR *needle)
{
  return wcsstr(haystack,needle);
}

static void TestEmptyState(void)
{
  WCHAR buffer[64];

  Err_Clear();
  Check(!Err_Occurred(),L"fresh state has no error");
  Check(Err_GetCode() == 0,L"fresh state has no error code");
  wcscpy_s(buffer,COUNT_OF(buffer),L"sentinel");
  Check(!Err_Describe(buffer,COUNT_OF(buffer)),L"Describe returns FALSE without an error");
  Check(buffer[0] == L'\0',L"Describe clears the buffer without an error");
}

static void TestCaptureCode(void)
{
  WCHAR buffer[512];

  Err_Clear();
  Err_Capture(ERROR_FILE_NOT_FOUND);
  Check(Err_Occurred(),L"captured error is reported");
  Check(Err_GetCode() == ERROR_FILE_NOT_FOUND,L"GetCode returns the captured code");
  Check(Err_Describe(buffer,COUNT_OF(buffer)),L"captured error describes");
  Check(Find(buffer,L"2") != NULL || Find(buffer,L"cannot find") != NULL,
    L"description mentions the code or system text");
}

static void TestContextOrder(void)
{
  WCHAR buffer[512];

  Err_Clear();
  Err_Capture(ERROR_ACCESS_DENIED);
  Err_Context(L"Saving settings");
  Err_ContextFormat(L"Writing \"%ls\"",L"C:\\notes\\test.ini");

  Check(Err_Describe(buffer,COUNT_OF(buffer)),L"context chain describes");
  Check(Find(buffer,L"Saving settings\nWriting \"C:\\notes\\test.ini\"\n") == buffer,
    L"frames are listed outermost first");
  Check(Find(buffer,L"Saving settings") < Find(buffer,L"Writing"),
    L"first context stays before the second");
}

static void TestUnknownCode(void)
{
  WCHAR buffer[512];

  Err_Clear();
  Err_Capture(0xDEADBEEFUL);
  Check(Err_Describe(buffer,COUNT_OF(buffer)),L"unknown code still describes");
  Check(Find(buffer,L"DEADBEEF") != NULL,L"unknown code falls back to hex");
  Check(Find(buffer,L"Windows error") != NULL,L"unknown code is labelled");
}

static void TestContextLastError(void)
{
  WCHAR buffer[512];

  Err_Clear();
  SetLastError(ERROR_ALREADY_EXISTS);
  Err_ContextLastError(L"Creating \"%ls\"",L"folder");
  Check(Err_Occurred(),L"ContextLastError records an error");
  Check(Err_Describe(buffer,COUNT_OF(buffer)),L"ContextLastError describes");
  Check(Find(buffer,L"Creating \"folder\"\n") == buffer,L"context is included");
}

static void TestTruncation(void)
{
  WCHAR small[8];
  WCHAR buffer[4096];
  WCHAR longText[400];
  int i;

  Err_Clear();
  Err_Capture(ERROR_ACCESS_DENIED);
  Err_Context(L"Truncation test");
  Check(Err_Describe(small,COUNT_OF(small)),L"small buffer still reports an error");
  Check(wcslen(small) == COUNT_OF(small) - 1,L"small buffer is always terminated");
  wprintf(L"  truncated: %ls\n",small);

  Err_Clear();
  for (i = 0; i < 20; i++) {
    _snwprintf_s(longText,COUNT_OF(longText),_TRUNCATE,
      L"The quick brown fox jumps over the lazy dog %d",i);
    Err_Context(longText);
  }
  Err_Capture(ERROR_ACCESS_DENIED);
  Check(Err_Describe(buffer,COUNT_OF(buffer)),L"many frames still describe");
  Check(Find(buffer,L"jumps over the lazy dog 0") != NULL,
    L"first frame is retained when the chain is full");
}

typedef struct _THREADSTATE
{
  BOOL bOccurred;
  DWORD dwCode;
  WCHAR szText[256];
}
THREADSTATE;

static DWORD WINAPI WorkerThread(LPVOID pParam)
{
  THREADSTATE *state = (THREADSTATE *)pParam;

  Err_Clear();
  Err_Capture(ERROR_ACCESS_DENIED);
  Err_Context(L"worker context");
  state->bOccurred = Err_Occurred();
  state->dwCode = 0;
  Err_Describe(state->szText,COUNT_OF(state->szText));
  return 0;
}

static void TestThreadIsolation(void)
{
  WCHAR buffer[512];
  THREADSTATE state;
  HANDLE thread;
  DWORD wait;

  ZeroMemory(&state,sizeof(state));

  Err_Clear();
  Err_Capture(ERROR_FILE_NOT_FOUND);
  Err_Context(L"main context");

  thread = CreateThread(NULL,0,WorkerThread,&state,0,NULL);
  Check(thread != NULL,L"worker thread started");
  if (thread == NULL)
    return;

  wait = WaitForSingleObject(thread,5000);
  CloseHandle(thread);
  Check(wait == WAIT_OBJECT_0,L"worker thread finished");
  Check(state.bOccurred,L"worker saw its own error");
  Check(Find(state.szText,L"worker context") != NULL,L"worker chain is independent");

  Check(Err_Describe(buffer,COUNT_OF(buffer)),L"main error survives the worker");
  Check(Find(buffer,L"main context") != NULL,L"main context is intact");
  Check(Find(buffer,L"worker context") == NULL,L"worker context did not leak");
  Check(Find(buffer,L"cannot find") != NULL || Find(buffer,L"2") != NULL,
    L"main root cause is intact");
}

static void TestClear(void)
{
  WCHAR buffer[64];

  Err_Clear();
  Err_Capture(ERROR_ACCESS_DENIED);
  Err_Context(L"context");
  Err_Clear();
  Check(!Err_Occurred(),L"Clear drops the error");
  Check(Err_GetCode() == 0,L"Clear drops the error code");
  Check(!Err_Describe(buffer,COUNT_OF(buffer)),L"Describe is empty after Clear");
}

int wmain(void)
{
  wprintf(L"error-chain\n");

  TestEmptyState();
  TestCaptureCode();
  TestContextOrder();
  TestUnknownCode();
  TestContextLastError();
  TestTruncation();
  TestThreadIsolation();
  TestClear();

  if (g_failed > 0) {
    wprintf(L"%d check(s) failed\n",g_failed);
    return 1;
  }

  wprintf(L"all error chain checks passed\n");
  return 0;
}
