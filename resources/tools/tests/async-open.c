// Asynchronous open integration test.
//
// Interactive opens read the file on the shared worker pool and apply it when
// the result arrives. This test drives that path through the recent-files
// dialog, which is the only interactive open that can be automated:
//
//   1. run the application on first.txt so the file is stored in the MRU,
//   2. run it again on second.txt,
//   3. open the recent-files dialog, move the selection to first.txt and press
//      OK, and
//   4. wait for the window title to name first.txt.
//
// The application under test is taken from NP2_TEST_EXE, or from
// bin/x64/Release/notepad2.exe relative to the repository root. The test exits
// with 77 (skip) when no executable is available.

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <commctrl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "comctl32.lib")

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

  wcscpy_s(buffer,count,L"bin\\x64\\Release\\notepad2.exe");
  if (GetFileAttributesW(buffer) != INVALID_FILE_ATTRIBUTES)
    return TRUE;

  wcscpy_s(buffer,count,L"bin\\x64\\Debug\\notepad2.exe");
  return GetFileAttributesW(buffer) != INVALID_FILE_ATTRIBUTES;
}

static BOOL CreateTestFolder(WCHAR *folder,size_t count)
{
  WCHAR tempPath[MAX_PATH];
  DWORD length = GetTempPathW(_countof(tempPath),tempPath);
  if (length == 0 || length >= _countof(tempPath))
    return FALSE;

  swprintf_s(folder,count,L"%lsnotepad2-async-test-%lu-%lu",
             tempPath,GetCurrentProcessId(),GetTickCount());
  return CreateDirectoryW(folder,NULL) != 0;
}

static BOOL WriteTestFile(const WCHAR *folder,const WCHAR *name,const char *text)
{
  WCHAR path[MAX_PATH];
  HANDLE handle;
  DWORD written = 0;

  swprintf_s(path,_countof(path),L"%ls\\%ls",folder,name);
  handle = CreateFileW(path,GENERIC_WRITE,0,NULL,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
  if (handle == INVALID_HANDLE_VALUE)
    return FALSE;

  WriteFile(handle,text,(DWORD)strlen(text),&written,NULL);
  CloseHandle(handle);
  return TRUE;
}

static void RemoveTestFolder(const WCHAR *folder)
{
  WCHAR path[MAX_PATH * 2];

  swprintf_s(path,_countof(path),L"%ls\\first.txt",folder);
  DeleteFileW(path);
  swprintf_s(path,_countof(path),L"%ls\\second.txt",folder);
  DeleteFileW(path);
  swprintf_s(path,_countof(path),L"%ls\\notepad2.ini",folder);
  DeleteFileW(path);
  swprintf_s(path,_countof(path),L"%ls\\notepad2.exe",folder);
  DeleteFileW(path);
  RemoveDirectory(folder);
}

static BOOL StartApplication(const WCHAR *folder,const WCHAR *executable,
                             const WCHAR *file,PROCESS_INFORMATION *process,
                             HWND *main)
{
  WCHAR commandLine[MAX_PATH * 3];
  STARTUPINFOW startup;

  swprintf_s(commandLine,_countof(commandLine),L"\"%ls\" -n \"%ls\"",executable,file);
  ZeroMemory(&startup,sizeof(startup));
  ZeroMemory(process,sizeof(*process));
  startup.cb = sizeof(startup);

  if (!CreateProcessW(executable,commandLine,NULL,NULL,FALSE,0,NULL,folder,&startup,process))
    return FALSE;

  WaitForInputIdle(process->hProcess,5000);
  return WaitForWindow(process->dwProcessId,FALSE,main);
}

static BOOL StopApplication(PROCESS_INFORMATION *process,HWND main)
{
  DWORD exitCode = 0;

  PostMessageW(main,WM_CLOSE,0,0);
  if (WaitForSingleObject(process->hProcess,TIMEOUT_MS) != WAIT_OBJECT_0)
    return FALSE;

  GetExitCodeProcess(process->hProcess,&exitCode);
  return exitCode == 0;
}

int wmain(void)
{
  WCHAR application[MAX_PATH];
  WCHAR folder[MAX_PATH];
  WCHAR executable[MAX_PATH];
  WCHAR first[MAX_PATH];
  WCHAR second[MAX_PATH];
  HWND main = NULL;
  HWND dialog = NULL;
  PROCESS_INFORMATION process;
  BOOL ok = TRUE;

  if (!FindApplicationPath(application,_countof(application))) {
    wprintf(L"SKIP: application not built (set NP2_TEST_EXE to override)\n");
    return EXIT_SKIP;
  }

  if (!CreateTestFolder(folder,_countof(folder))) {
    wprintf(L"FAIL: could not create a temporary folder\n");
    return 1;
  }

  swprintf_s(executable,_countof(executable),L"%ls\\notepad2.exe",folder);
  swprintf_s(first,_countof(first),L"%ls\\first.txt",folder);
  swprintf_s(second,_countof(second),L"%ls\\second.txt",folder);

  if (!CopyFileW(application,executable,FALSE) ||
      !WriteTestFile(folder,L"first.txt","first file\r\n") ||
      !WriteTestFile(folder,L"second.txt","second file\r\n")) {
    wprintf(L"FAIL: could not prepare the test folder\n");
    RemoveTestFolder(folder);
    return 1;
  }

  // First run: put first.txt into the recent list and save the settings.
  wprintf(L"Storing first.txt in the recent list ... ");
  fflush(stdout);
  if (!StartApplication(folder,executable,first,&process,&main) ||
      !WaitForTitleContaining(main,L"first.txt")) {
    wprintf(L"FAIL: first run did not open the file\n");
    RemoveTestFolder(folder);
    return 1;
  }
  if (!StopApplication(&process,main)) {
    wprintf(L"FAIL: first run did not close cleanly\n");
    TerminateProcess(process.hProcess,1);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
    RemoveTestFolder(folder);
    return 1;
  }
  CloseHandle(process.hThread);
  CloseHandle(process.hProcess);
  wprintf(L"ok\n");

  // Second run: open second.txt, then switch to first.txt through the dialog.
  wprintf(L"Launching with second.txt ... ");
  fflush(stdout);
  if (!StartApplication(folder,executable,second,&process,&main)) {
    wprintf(L"FAIL: the application did not start\n");
    RemoveTestFolder(folder);
    return 1;
  }
  if (!WaitForTitleContaining(main,L"second.txt")) {
    wprintf(L"FAIL: second.txt did not load\n");
    ok = FALSE;
    goto cleanup;
  }
  wprintf(L"ok\n");

  wprintf(L"Opening first.txt through the recent list ... ");
  fflush(stdout);
  if (!PostMessageW(main,WM_COMMAND,IDM_FILE_RECENT,0) ||
      !WaitForWindow(process.dwProcessId,TRUE,&dialog)) {
    wprintf(L"FAIL: the recent-files dialog did not appear\n");
    ok = FALSE;
    goto cleanup;
  }

  {
    HWND list = FindWindowExW(dialog,NULL,L"SysListView32",NULL);
    if (list == NULL) {
      wprintf(L"FAIL: the list view was not found\n");
      ok = FALSE;
      goto cleanup;
    }

    // Item 0 is second.txt (just loaded); one step down selects first.txt.
    PostMessageW(list,WM_KEYDOWN,VK_DOWN,0);
    PostMessageW(list,WM_KEYUP,VK_DOWN,0);
    Sleep(100);
    if (!PostMessageW(dialog,WM_COMMAND,IDOK,0)) {
      wprintf(L"FAIL: could not confirm the dialog\n");
      ok = FALSE;
      goto cleanup;
    }
  }

  if (!WaitForClose(dialog)) {
    wprintf(L"FAIL: the dialog did not close (nothing selected?)\n");
    ok = FALSE;
    goto cleanup;
  }

  if (!WaitForTitleContaining(main,L"first.txt")) {
    wprintf(L"FAIL: first.txt was not opened in the background\n");
    ok = FALSE;
    goto cleanup;
  }

  if (WaitForSingleObject(process.hProcess,0) == WAIT_OBJECT_0) {
    wprintf(L"FAIL: the application exited while loading\n");
    ok = FALSE;
    goto cleanup;
  }
  wprintf(L"ok\n");

  wprintf(L"Closing the application ... ");
  fflush(stdout);
  if (!StopApplication(&process,main)) {
    wprintf(L"FAIL: the application did not close cleanly\n");
    ok = FALSE;
  }
  else
    wprintf(L"ok\n");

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
