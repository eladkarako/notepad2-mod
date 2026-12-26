// Recent-files dialog integration test.
//
// The dialog extracts file icons on the shared worker pool; this test opens
// and closes it repeatedly while the jobs may still be running, so cancelled
// jobs and results that arrive after the dialog closed are exercised. It also
// waits long enough once for the icons to be applied.
//
// The application under test is taken from NP2_TEST_EXE, or from
// bin/x64/Release/notepad2_x64.exe relative to the repository root. The test exits
// with 77 (skip) when no executable is available.

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>

#pragma comment(lib, "user32.lib")

#define EXIT_SKIP 77
#define APP_CLASS L"Notepad2U"
#define DIALOG_CLASS L"#32770"
#define TIMEOUT_MS 8000
#define IDM_FILE_RECENT 40020

typedef struct {
  DWORD pid;
  HWND hwnd;
} WindowSearch;

static BOOL CALLBACK FindMainWindowProc(HWND hwnd,LPARAM lParam)
{
  WindowSearch *search = (WindowSearch *)lParam;
  DWORD pid = 0;
  WCHAR className[64];

  GetWindowThreadProcessId(hwnd,&pid);
  if (pid != search->pid || GetWindow(hwnd,GW_OWNER) != NULL || !IsWindowVisible(hwnd))
    return TRUE;

  className[0] = L'\0';
  GetClassNameW(hwnd,className,_countof(className));
  if (lstrcmpW(className,APP_CLASS) != 0)
    return TRUE;

  search->hwnd = hwnd;
  return FALSE;
}

static BOOL CALLBACK FindDialogProc(HWND hwnd,LPARAM lParam)
{
  WindowSearch *search = (WindowSearch *)lParam;
  DWORD pid = 0;
  WCHAR className[64];

  GetWindowThreadProcessId(hwnd,&pid);
  if (pid != search->pid || !IsWindowVisible(hwnd))
    return TRUE;

  className[0] = L'\0';
  GetClassNameW(hwnd,className,_countof(className));
  if (lstrcmpW(className,DIALOG_CLASS) != 0)
    return TRUE;

  search->hwnd = hwnd;
  return FALSE;
}

static HWND FindWindowForProcess(DWORD pid,BOOL dialog)
{
  WindowSearch search;
  search.pid = pid;
  search.hwnd = NULL;
  EnumWindows(dialog ? FindDialogProc : FindMainWindowProc,(LPARAM)&search);
  return search.hwnd;
}

static BOOL WaitForWindow(DWORD pid,BOOL dialog,HWND *out)
{
  DWORD waited = 0;
  for (;;) {
    HWND hwnd = FindWindowForProcess(pid,dialog);
    if (hwnd != NULL) {
      *out = hwnd;
      return TRUE;
    }
    if (waited >= TIMEOUT_MS)
      return FALSE;
    Sleep(100);
    waited += 100;
  }
}

static BOOL WaitForTitleContaining(HWND hwnd,const WCHAR *text)
{
  DWORD waited = 0;
  WCHAR title[512];

  for (;;) {
    title[0] = L'\0';
    GetWindowTextW(hwnd,title,_countof(title));
    if (wcsstr(title,text) != NULL)
      return TRUE;
    if (waited >= TIMEOUT_MS)
      return FALSE;
    Sleep(50);
    waited += 50;
  }
}

static BOOL WaitForClose(HWND hwnd)
{
  DWORD waited = 0;
  while (IsWindow(hwnd)) {
    if (waited >= TIMEOUT_MS)
      return FALSE;
    Sleep(50);
    waited += 50;
  }
  return TRUE;
}

static BOOL FindApplicationPath(WCHAR *buffer,size_t count)
{
  DWORD length = GetEnvironmentVariableW(L"NP2_TEST_EXE",buffer,(DWORD)count);
  if (length > 0 && length < count)
    return GetFileAttributesW(buffer) != INVALID_FILE_ATTRIBUTES;

  wcscpy_s(buffer,count,L"bin\\x64\\Release\\notepad2_x64.exe");
  if (GetFileAttributesW(buffer) != INVALID_FILE_ATTRIBUTES)
    return TRUE;

  wcscpy_s(buffer,count,L"bin\\x64\\Debug\\notepad2_x64.exe");
  return GetFileAttributesW(buffer) != INVALID_FILE_ATTRIBUTES;
}

static BOOL CreateTestFolder(WCHAR *folder,size_t count)
{
  WCHAR tempPath[MAX_PATH];
  DWORD length = GetTempPathW(_countof(tempPath),tempPath);
  if (length == 0 || length >= _countof(tempPath))
    return FALSE;

  swprintf_s(folder,count,L"%lsnotepad2-recent-test-%lu-%lu",
             tempPath,GetCurrentProcessId(),GetTickCount());
  return CreateDirectoryW(folder,NULL) != 0;
}

static BOOL WriteTestFile(const WCHAR *folder,WCHAR *file,size_t count)
{
  HANDLE handle;
  DWORD written = 0;

  swprintf_s(file,count,L"%ls\\recent.txt",folder);
  handle = CreateFileW(file,GENERIC_WRITE,0,NULL,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
  if (handle == INVALID_HANDLE_VALUE)
    return FALSE;

  WriteFile(handle,"recent file\r\n",13,&written,NULL);
  CloseHandle(handle);
  return TRUE;
}

static void RemoveTestFolder(const WCHAR *folder)
{
  WCHAR path[MAX_PATH * 2];

  swprintf_s(path,_countof(path),L"%ls\\recent.txt",folder);
  DeleteFileW(path);
  swprintf_s(path,_countof(path),L"%ls\\notepad2.ini",folder);
  DeleteFileW(path);
  swprintf_s(path,_countof(path),L"%ls\\notepad2.exe",folder);
  DeleteFileW(path);
  RemoveDirectory(folder);
}

int wmain(void)
{
  WCHAR application[MAX_PATH];
  WCHAR folder[MAX_PATH];
  WCHAR executable[MAX_PATH];
  WCHAR file[MAX_PATH];
  WCHAR commandLine[MAX_PATH * 3];
  HWND main = NULL;
  STARTUPINFOW startup;
  PROCESS_INFORMATION process;
  DWORD exitCode = 0;
  BOOL ok = TRUE;
  int attempt;

  if (!FindApplicationPath(application,_countof(application))) {
    wprintf(L"SKIP: application not built (set NP2_TEST_EXE to override)\n");
    return EXIT_SKIP;
  }

  if (!CreateTestFolder(folder,_countof(folder))) {
    wprintf(L"FAIL: could not create a temporary folder\n");
    return 1;
  }

  swprintf_s(executable,_countof(executable),L"%ls\\notepad2.exe",folder);
  if (!CopyFileW(application,executable,FALSE) ||
      !WriteTestFile(folder,file,_countof(file))) {
    wprintf(L"FAIL: could not prepare the test folder\n");
    RemoveTestFolder(folder);
    return 1;
  }

  swprintf_s(commandLine,_countof(commandLine),L"\"%ls\" -n -f0 \"%ls\"",executable,file);
  ZeroMemory(&startup,sizeof(startup));
  ZeroMemory(&process,sizeof(process));
  startup.cb = sizeof(startup);

  wprintf(L"Launching %ls\n",executable);
  if (!CreateProcessW(executable,commandLine,NULL,NULL,FALSE,0,NULL,folder,&startup,&process)) {
    wprintf(L"FAIL: CreateProcess failed (%lu)\n",GetLastError());
    RemoveTestFolder(folder);
    return 1;
  }

  WaitForInputIdle(process.hProcess,5000);
  if (!WaitForWindow(process.dwProcessId,FALSE,&main)) {
    wprintf(L"FAIL: main window did not appear\n");
    ok = FALSE;
    goto cleanup;
  }

  // The file must be loaded (and therefore be in the recent list) first.
  if (!WaitForTitleContaining(main,L"recent.txt")) {
    wprintf(L"FAIL: the file did not load\n");
    ok = FALSE;
    goto cleanup;
  }
  wprintf(L"ok   file loaded and added to the recent list\n");

  for (attempt = 0; attempt < 8; attempt++) {
    HWND dialog = NULL;

    wprintf(L"  open/close %d ... ",attempt + 1);
    fflush(stdout);

    if (!PostMessageW(main,WM_COMMAND,IDM_FILE_RECENT,0)) {
      wprintf(L"FAIL: could not post the command\n");
      ok = FALSE;
      break;
    }

    if (!WaitForWindow(process.dwProcessId,TRUE,&dialog)) {
      wprintf(L"FAIL: dialog did not appear\n");
      ok = FALSE;
      break;
    }

    // Half of the runs close while the icon jobs are still in flight, the
    // others give the worker time to post its results first.
    if ((attempt & 1) != 0)
      Sleep(500);

    PostMessageW(dialog,WM_COMMAND,IDCANCEL,0);

    if (!WaitForClose(dialog)) {
      wprintf(L"FAIL: dialog did not close\n");
      ok = FALSE;
      break;
    }

    if (WaitForSingleObject(process.hProcess,0) == WAIT_OBJECT_0) {
      GetExitCodeProcess(process.hProcess,&exitCode);
      wprintf(L"FAIL: application exited with 0x%08lX\n",exitCode);
      ok = FALSE;
      break;
    }

    wprintf(L"ok\n");
  }

  if (ok) {
    wprintf(L"Closing the application ... ");
    fflush(stdout);
    PostMessageW(main,WM_CLOSE,0,0);
    if (WaitForSingleObject(process.hProcess,5000) != WAIT_OBJECT_0) {
      wprintf(L"FAIL: application did not close\n");
      ok = FALSE;
    }
    else {
      GetExitCodeProcess(process.hProcess,&exitCode);
      if (exitCode != 0) {
        wprintf(L"FAIL: application closed with code 0x%08lX\n",exitCode);
        ok = FALSE;
      }
      else {
        wprintf(L"ok\n");
      }
    }
  }

cleanup:
  if (!ok) {
    if (WaitForSingleObject(process.hProcess,0) != WAIT_OBJECT_0)
      TerminateProcess(process.hProcess,1);
  }

  CloseHandle(process.hThread);
  CloseHandle(process.hProcess);
  RemoveTestFolder(folder);
  return ok ? 0 : 1;
}
