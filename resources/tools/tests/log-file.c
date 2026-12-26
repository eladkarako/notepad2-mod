// LOG file integration test.
//
// A file whose first four characters are ".LOG" gets the current date appended
// when it is opened (the historical Notepad .LOG feature). The check reads the
// document into a small stack buffer, which used to overflow by one byte and
// tripped the Debug runtime check; this test drives the real executable:
//
//   1. start the application on a file that begins with ".LOG",
//   2. wait for the modified marker, which the inserted date sets,
//   3. save the document and wait for the marker to clear and the file to grow,
//   4. close the window, which must exit without a save prompt.
//
// The application under test is taken from NP2_TEST_EXE, or from
// bin/x64/Release/notepad2_x64.exe relative to the repository root. The test exits
// with 77 (skip) when no executable is available.

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#pragma comment(lib, "user32.lib")

#define EXIT_SKIP 77
#define APP_CLASS L"Notepad2U"
#define TIMEOUT_MS 8000
#define IDM_FILE_SAVE 40004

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

static BOOL WaitForMainWindow(DWORD pid,HWND *out)
{
  DWORD waited = 0;

  for (;;) {
    WindowSearch search;
    search.pid = pid;
    search.hwnd = NULL;
    EnumWindows(FindMainWindowProc,(LPARAM)&search);
    if (search.hwnd != NULL) {
      *out = search.hwnd;
      return TRUE;
    }
    if (waited >= TIMEOUT_MS)
      return FALSE;
    Sleep(100);
    waited += 100;
  }
}

static BOOL WaitForModified(HWND hwnd,BOOL bModified)
{
  DWORD waited = 0;
  WCHAR title[512];

  for (;;) {
    title[0] = L'\0';
    GetWindowTextW(hwnd,title,_countof(title));
    if ((title[0] == L'*') == bModified)
      return TRUE;
    if (waited >= TIMEOUT_MS)
      return FALSE;
    Sleep(50);
    waited += 50;
  }
}

static BOOL FindApplicationPath(WCHAR *buffer,size_t count)
{
  DWORD length = GetEnvironmentVariableW(L"NP2_TEST_EXE",buffer,(DWORD)count);
  if (length > 0 && length < count &&
      GetFileAttributesW(buffer) != INVALID_FILE_ATTRIBUTES)
    return TRUE;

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
  if (length == 0 || length >= (DWORD)_countof(tempPath))
    return FALSE;

  swprintf_s(folder,count,L"%lsnotepad2-log-test-%lu-%lu",
             tempPath,GetCurrentProcessId(),GetTickCount());
  return CreateDirectoryW(folder,NULL) != 0;
}

static BOOL WriteTestFile(const WCHAR *path,const char *text)
{
  HANDLE handle;
  DWORD written = 0;

  handle = CreateFileW(path,GENERIC_WRITE,0,NULL,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
  if (handle == INVALID_HANDLE_VALUE)
    return FALSE;

  WriteFile(handle,text,(DWORD)strlen(text),&written,NULL);
  CloseHandle(handle);
  return TRUE;
}

// The application keeps the file open for sharing, so open the same way.
static BOOL FileSize(const WCHAR *path,DWORD *size)
{
  HANDLE handle;
  LARGE_INTEGER length;

  handle = CreateFileW(path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,
                       NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
  if (handle == INVALID_HANDLE_VALUE)
    return FALSE;

  if (!GetFileSizeEx(handle,&length)) {
    CloseHandle(handle);
    return FALSE;
  }
  CloseHandle(handle);

  *size = (DWORD)length.QuadPart;
  return TRUE;
}

static void RemoveTestFolder(const WCHAR *folder)
{
  static const WCHAR *names[] = { L"log.txt", L"recent.txt", L"notepad2.ini", L"notepad2.exe" };
  WCHAR path[MAX_PATH];
  size_t i;

  for (i = 0; i < _countof(names); i++) {
    swprintf_s(path,_countof(path),L"%ls\\%ls",folder,names[i]);
    SetFileAttributesW(path,FILE_ATTRIBUTE_NORMAL);
    DeleteFileW(path);
  }
  RemoveDirectory(folder);
}

int wmain(void)
{
  static const char text[] = ".LOG\r\nline one\r\n";
  WCHAR application[MAX_PATH];
  WCHAR folder[MAX_PATH];
  WCHAR executable[MAX_PATH];
  WCHAR target[MAX_PATH];
  WCHAR commandLine[MAX_PATH];
  STARTUPINFOW startup;
  PROCESS_INFORMATION process;
  HWND main = NULL;
  DWORD size = 0;
  DWORD exitCode = 0;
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
  swprintf_s(target,_countof(target),L"%ls\\log.txt",folder);
  swprintf_s(commandLine,_countof(commandLine),L"\"%ls\" -n \"%ls\"",executable,target);

  if (!CopyFileW(application,executable,FALSE) ||
      !WriteTestFile(target,text)) {
    wprintf(L"FAIL: could not prepare the test folder\n");
    RemoveTestFolder(folder);
    return 1;
  }

  ZeroMemory(&startup,sizeof(startup));
  ZeroMemory(&process,sizeof(process));
  startup.cb = sizeof(startup);

  wprintf(L"Opening a .LOG file ... ");
  fflush(stdout);
  if (!CreateProcessW(executable,commandLine,NULL,NULL,FALSE,0,NULL,folder,&startup,&process)) {
    wprintf(L"FAIL: the application did not start\n");
    RemoveTestFolder(folder);
    return 1;
  }
  WaitForInputIdle(process.hProcess,5000);

  if (!WaitForMainWindow(process.dwProcessId,&main)) {
    wprintf(L"FAIL: the window was not found\n");
    ok = FALSE;
    goto cleanup;
  }

  // The inserted date marks the new document modified; the old code corrupted
  // its stack in this check, which the Debug runtime traps.
  if (!WaitForModified(main,TRUE)) {
    wprintf(L"FAIL: the date was not inserted\n");
    ok = FALSE;
    goto cleanup;
  }

  if (!PostMessageW(main,WM_COMMAND,IDM_FILE_SAVE,0)) {
    wprintf(L"FAIL: could not send the save command\n");
    ok = FALSE;
    goto cleanup;
  }

  if (!WaitForModified(main,FALSE)) {
    wprintf(L"FAIL: the document stayed marked modified after the save\n");
    ok = FALSE;
    goto cleanup;
  }

  if (!FileSize(target,&size) || size <= (DWORD)strlen(text)) {
    wprintf(L"FAIL: the saved file did not grow (%lu bytes)\n",size);
    ok = FALSE;
    goto cleanup;
  }
  wprintf(L"ok\n");

  wprintf(L"Closing the application ... ");
  fflush(stdout);
  PostMessageW(main,WM_CLOSE,0,0);
  if (WaitForSingleObject(process.hProcess,TIMEOUT_MS) != WAIT_OBJECT_0) {
    wprintf(L"FAIL: the application did not close (save prompt?)\n");
    ok = FALSE;
    goto cleanup;
  }
  GetExitCodeProcess(process.hProcess,&exitCode);
  if (exitCode != 0) {
    wprintf(L"FAIL: the application exited with code %lu\n",exitCode);
    ok = FALSE;
    goto cleanup;
  }
  wprintf(L"ok\n");

cleanup:
  if (WaitForSingleObject(process.hProcess,0) != WAIT_OBJECT_0) {
    TerminateProcess(process.hProcess,1);
    WaitForSingleObject(process.hProcess,5000);
  }

  CloseHandle(process.hThread);
  CloseHandle(process.hProcess);
  RemoveTestFolder(folder);

  return ok ? 0 : 1;
}
