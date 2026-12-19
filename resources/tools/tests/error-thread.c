// uses: Error.c
//
// Error chains are thread-local: concurrent worker threads keep independent
// root causes and context frames, and none of them leak into the caller.

#include "unit_test.h"
#include "Error.h"

#define WORKER_COUNT 8

typedef struct {
  DWORD code;
  int index;
  BOOL ok;
} WORKER_INFO;

static DWORD WINAPI WorkerProc(LPVOID param)
{
  WORKER_INFO *info = (WORKER_INFO *)param;
  WCHAR buffer[512];
  WCHAR expected[64];

  Err_Clear();
  SetLastError(info->code);
  Err_ContextFormat(L"Worker %d first",info->index);
  Err_ContextLastError(L"Worker %d failed",info->index);

  info->ok = Err_Occurred() &&
             Err_GetCode() == info->code &&
             Err_Describe(buffer,_countof(buffer)) &&
             wcsstr(buffer,L"Worker") != NULL &&
             wcsstr(buffer,L"failed") != NULL;

  swprintf_s(expected,_countof(expected),L"Worker %d",info->index);
  if (!wcsstr(buffer,expected))
    info->ok = FALSE;

  // A later clear on the worker must not affect any other thread.
  Err_Clear();
  if (Err_Occurred())
    info->ok = FALSE;
  return 0;
}

int wmain(void)
{
  WORKER_INFO info[WORKER_COUNT];
  HANDLE threads[WORKER_COUNT];
  WCHAR buffer[512];
  int i;

  Err_Clear();
  Err_Context(L"main thread context");
  Err_Capture(ERROR_SHARING_VIOLATION);

  for (i = 0; i < WORKER_COUNT; i++) {
    info[i].code = 100 + (DWORD)i;
    info[i].index = i;
    info[i].ok = FALSE;
    threads[i] = CreateThread(NULL,0,WorkerProc,&info[i],0,NULL);
    Check(threads[i] != NULL,L"worker thread is created");
  }

  for (i = 0; i < WORKER_COUNT; i++) {
    if (threads[i] != NULL) {
      WaitForSingleObject(threads[i],10000);
      CloseHandle(threads[i]);
    }
  }

  for (i = 0; i < WORKER_COUNT; i++)
    Check(info[i].ok,L"worker keeps its own chain and clears it");

  Check(Err_Occurred() && Err_GetCode() == ERROR_SHARING_VIOLATION,
        L"main thread capture survives workers");
  Check(Err_Describe(buffer,_countof(buffer)) &&
        wcscmp(buffer,L"main thread context\n") != 0 &&
        wcsstr(buffer,L"main thread context") != NULL &&
        wcsstr(buffer,L"Worker") == NULL,
        L"main thread context is unchanged by workers");

  Err_Clear();
  SetLastError(ERROR_FILE_NOT_FOUND);
  Err_CaptureLastError();
  Check(Err_GetCode() == ERROR_FILE_NOT_FOUND,
        L"capture-last-error reads the calling thread's last error");
  Check(Err_Occurred(),L"capture-last-error marks an error");

  Err_Clear();
  return UnitFinish();
}
