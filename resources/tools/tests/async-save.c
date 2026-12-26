// uses: PathHelper.c
//
// Asynchronous save integration test.
//
// Interactive Save snapshots the document on the UI thread and converts and
// writes it on the shared worker pool. This test drives that path through the
// real executable:
//
//   1. start the application on a file,
//   2. type a marker into the Scintilla editor with WM_CHAR and wait for the
//      modified marker in the title,
//   3. send the Save command, wait for the marker to appear in the file and for
//      the modified marker to disappear,
//   4. close the window, which must exit without a save prompt.
//
// The second run repeats the same steps on a file in a directory tree longer
// than MAX_PATH, so the background write goes through the long-path helpers.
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
#include "PathHelper.h"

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

static BOOL WaitForTitle(HWND hwnd,const WCHAR *text,BOOL bModified)
{
  DWORD waited = 0;
  WCHAR title[512];

  for (;;) {
    title[0] = L'\0';
    GetWindowTextW(hwnd,title,_countof(title));
    if (wcsstr(title,text) != NULL && (title[0] == L'*') == bModified)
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
  if (length == 0 || length >= _countof(tempPath))
    return FALSE;

  swprintf_s(folder,count,L"%lsnotepad2-save-test-%lu-%lu",
             tempPath,GetCurrentProcessId(),GetTickCount());
  return CreateDirectoryW(folder,NULL) != 0;
}

// Builds a path longer than MAX_PATH below the test folder. Ten segments of 32
// characters keep every component well below the 255-character limit.
static void BuildDeepPath(const WCHAR *folder,WCHAR *deep,size_t count)
{
  int i;

  wcscpy_s(deep,count,folder);
  for (i = 0; i < 10; i++)
    wcscat_s(deep,count,L"\\abcdefghijklmnopqrstuvwxyz012345");
}

static BOOL WriteTestFile(const WCHAR *path,const char *text)
{
  WCHAR extended[MAX_PATH_LONG];
  HANDLE handle;
  DWORD written = 0;

  if (!PathToExtendedPath(path,extended,_countof(extended)))
    return FALSE;

  handle = CreateFileW(extended,GENERIC_WRITE,0,NULL,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
  if (handle == INVALID_HANDLE_VALUE)
    return FALSE;

  WriteFile(handle,text,(DWORD)strlen(text),&written,NULL);
  CloseHandle(handle);
  return TRUE;
}

// Reads the whole file; the application keeps it open for sharing, so open the
// same way. Returns FALSE while the file cannot be read.
static BOOL FileContains(const WCHAR *path,const char *needle)
{
  WCHAR extended[MAX_PATH_LONG];
  HANDLE handle;
  char buffer[4096];
  DWORD length = 0;
  BOOL found;

  if (!PathToExtendedPath(path,extended,_countof(extended)))
    return FALSE;

  handle = CreateFileW(extended,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,
                       NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
  if (handle == INVALID_HANDLE_VALUE)
    return FALSE;

  if (!ReadFile(handle,buffer,sizeof(buffer) - 1,&length,NULL)) {
    CloseHandle(handle);
    return FALSE;
  }
  CloseHandle(handle);

  buffer[length] = '\0';
  found = strstr(buffer,needle) != NULL;
  return found;
}

static BOOL WaitForFileText(const WCHAR *path,const char *needle)
{
  DWORD waited = 0;

  for (;;) {
    if (FileContains(path,needle))
      return TRUE;
    if (waited >= TIMEOUT_MS)
      return FALSE;
    Sleep(50);
    waited += 50;
  }
}

static BOOL RemoveTreeRecursive(const WCHAR *directory)
{
  WCHAR *pattern;
  WCHAR *child;
  WIN32_FIND_DATAW data;
  HANDLE find;
  size_t length = wcslen(directory);
  BOOL ok = TRUE;

  // The deep tree makes fixed-size buffers on the stack expensive at every
  // recursion level, so the two paths live on the heap.
  pattern = (WCHAR *)malloc((length + 3) * sizeof(WCHAR));
  child = (WCHAR *)malloc((length + MAX_PATH + 2) * sizeof(WCHAR));
  if (pattern == NULL || child == NULL) {
    free(pattern);
    free(child);
    return FALSE;
  }

  swprintf_s(pattern,length + 3,L"%ls\\*",directory);
  find = FindFirstFileW(pattern,&data);
  if (find != INVALID_HANDLE_VALUE) {
    do {
      if (lstrcmpW(data.cFileName,L".") == 0 ||
          lstrcmpW(data.cFileName,L"..") == 0)
        continue;
      swprintf_s(child,length + MAX_PATH + 2,L"%ls\\%ls",directory,data.cFileName);
      if (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
        if (!RemoveTreeRecursive(child))
          ok = FALSE;
      } else {
        SetFileAttributesW(child,FILE_ATTRIBUTE_NORMAL);
        if (!DeleteFileW(child))
          ok = FALSE;
      }
    } while (FindNextFileW(find,&data));
    FindClose(find);
  }

  if (!RemoveDirectoryW(directory))
    ok = FALSE;

  free(pattern);
  free(child);
  return ok;
}

static BOOL RemoveTree(const WCHAR *root)
{
  WCHAR path[MAX_PATH_LONG];

  if (!PathToExtendedPath(root,path,_countof(path)))
    return FALSE;

  RemoveTreeRecursive(path);
  return GetFileAttributesW(path) == INVALID_FILE_ATTRIBUTES;
}

static BOOL StartApplication(const WCHAR *folder,const WCHAR *executable,
                             const WCHAR *file,PROCESS_INFORMATION *process,
                             HWND *main)
{
  WCHAR commandLine[MAX_PATH_LONG];
  STARTUPINFOW startup;

  swprintf_s(commandLine,_countof(commandLine),L"\"%ls\" -n \"%ls\"",executable,file);
  ZeroMemory(&startup,sizeof(startup));
  ZeroMemory(process,sizeof(*process));
  startup.cb = sizeof(startup);

  if (!CreateProcessW(executable,commandLine,NULL,NULL,FALSE,0,NULL,folder,&startup,process))
    return FALSE;

  WaitForInputIdle(process->hProcess,5000);
  return WaitForMainWindow(process->dwProcessId,main);
}

// Runs one save scenario: load the file, type the marker, save, check the file
// and the title, then close and check a clean exit.
static BOOL RunScenario(const WCHAR *folder,const WCHAR *executable,
                        const WCHAR *file,const WCHAR *title,
                        const char *markerA)
{
  WCHAR marker[64];
  HWND main = NULL;
  HWND editor;
  PROCESS_INFORMATION process;
  DWORD exitCode = 0;
  BOOL ok = TRUE;

  swprintf_s(marker,_countof(marker),L"%hs",markerA);

  if (!StartApplication(folder,executable,file,&process,&main)) {
    wprintf(L"FAIL: the application did not start\n");
    return FALSE;
  }

  if (!WaitForTitle(main,title,FALSE)) {
    wprintf(L"FAIL: %ls did not load\n",title);
    ok = FALSE;
    goto cleanup;
  }

  editor = FindWindowExW(main,NULL,L"Scintilla",NULL);
  if (editor == NULL) {
    wprintf(L"FAIL: the editor window was not found\n");
    ok = FALSE;
    goto cleanup;
  }

  {
    const WCHAR *p = marker;

    while (*p != L'\0') {
      SendMessageW(editor,WM_CHAR,(WPARAM)*p,1);
      p++;
    }
  }

  if (!WaitForTitle(main,title,TRUE)) {
    wprintf(L"FAIL: the edit did not mark the document modified\n");
    ok = FALSE;
    goto cleanup;
  }

  if (!PostMessageW(main,WM_COMMAND,IDM_FILE_SAVE,0)) {
    wprintf(L"FAIL: could not send the save command\n");
    ok = FALSE;
    goto cleanup;
  }

  // The file must receive the typed text and the title must drop the marker.
  if (!WaitForFileText(file,markerA)) {
    wprintf(L"FAIL: the file did not receive the typed text\n");
    ok = FALSE;
    goto cleanup;
  }

  if (!WaitForTitle(main,title,FALSE)) {
    wprintf(L"FAIL: the document stayed marked modified after the save\n");
    ok = FALSE;
    goto cleanup;
  }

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

cleanup:
  if (WaitForSingleObject(process.hProcess,0) != WAIT_OBJECT_0) {
    TerminateProcess(process.hProcess,1);
    WaitForSingleObject(process.hProcess,5000);
  }

  CloseHandle(process.hThread);
  CloseHandle(process.hProcess);

  return ok;
}

int wmain(void)
{
  WCHAR application[MAX_PATH];
  WCHAR folder[MAX_PATH_LONG];
  WCHAR executable[MAX_PATH_LONG];
  WCHAR target[MAX_PATH_LONG];
  WCHAR deep[MAX_PATH_LONG];
  WCHAR deepFile[MAX_PATH_LONG];
  char markerA[64];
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
  swprintf_s(target,_countof(target),L"%ls\\target.txt",folder);
  BuildDeepPath(folder,deep,_countof(deep));
  swprintf_s(deepFile,_countof(deepFile),L"%ls\\deep-target.txt",deep);

  if (!CopyFileW(application,executable,FALSE) ||
      !WriteTestFile(target,"start\r\n")) {
    wprintf(L"FAIL: could not prepare the test folder\n");
    RemoveTree(folder);
    return 1;
  }

  wprintf(L"Saving a short path ... ");
  fflush(stdout);
  sprintf_s(markerA,_countof(markerA),"ASYNC-SAVE-%lu",GetCurrentProcessId());
  if (!RunScenario(folder,executable,target,L"target.txt",markerA)) {
    RemoveTree(folder);
    return 1;
  }
  wprintf(L"ok\n");

  if (wcslen(deepFile) <= MAX_PATH) {
    wprintf(L"FAIL: the deep path is not longer than MAX_PATH\n");
    RemoveTree(folder);
    return 1;
  }

  if (!PathCreateDirectoryTree(deep) || !WriteTestFile(deepFile,"deep start\r\n")) {
    wprintf(L"FAIL: could not create the deep file\n");
    RemoveTree(folder);
    return 1;
  }

  wprintf(L"Saving a path longer than MAX_PATH ... ");
  fflush(stdout);
  sprintf_s(markerA,_countof(markerA),"ASYNC-DEEP-SAVE-%lu",GetCurrentProcessId());
  if (!RunScenario(folder,executable,deepFile,L"deep-target.txt",markerA)) {
    RemoveTree(folder);
    return 1;
  }
  wprintf(L"ok\n");

  if (!RemoveTree(folder)) {
    wprintf(L"FAIL: could not remove the test folder\n");
    ok = FALSE;
  }

  return ok ? 0 : 1;
}
