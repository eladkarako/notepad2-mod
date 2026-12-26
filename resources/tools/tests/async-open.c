// uses: PathHelper.c
//
// Asynchronous open integration test.
//
// Interactive opens read the file on the shared worker pool and apply it when
// the result arrives. This test drives that path through the recent-files
// dialog, which is the only interactive open that can be automated:
//
//   1. run the application on first.txt so the file is stored in the MRU,
//   2. run it again on a file in a tree longer than MAX_PATH,
//   3. run it on second.txt, then switch to the deep file and to first.txt
//      through the recent-files dialog and wait for the titles to change,
//   4. request the deep file again and close the window immediately, so the
//      close races the background read.
//
// The application under test is taken from NP2_TEST_EXE, or from
// bin/x64/Release/notepad2_x64.exe relative to the repository root. The test exits
// with 77 (skip) when no executable is available.

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <commctrl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include "PathHelper.h"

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

// The dialog window appears before its list is filled, so wait for the items
// the caller is going to select.
static BOOL WaitForListItems(HWND list,int minimum)
{
  DWORD waited = 0;
  for (;;) {
    if ((int)SendMessageW(list,LVM_GETITEMCOUNT,0,0) >= minimum)
      return TRUE;
    if (waited >= TIMEOUT_MS)
      return FALSE;
    Sleep(50);
    waited += 50;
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

  swprintf_s(folder,count,L"%lsnotepad2-async-test-%lu-%lu",
             tempPath,GetCurrentProcessId(),GetTickCount());
  return CreateDirectoryW(folder,NULL) != 0;
}

static BOOL WriteFileAt(const WCHAR *path,const char *text)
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

static BOOL WriteTestFile(const WCHAR *folder,const WCHAR *name,const char *text)
{
  WCHAR path[MAX_PATH_LONG];

  swprintf_s(path,_countof(path),L"%ls\\%ls",folder,name);
  return WriteFileAt(path,text);
}

// The recent list is only persisted when SaveRecentFiles is enabled, and the
// application now keeps its implicit settings file next to the executable.
// Seed that file explicitly so the test does not depend on an unrelated copy
// elsewhere on the machine.
static BOOL WriteSettingsFile(const WCHAR *folder)
{
  static const WCHAR text[] =
    L"\xFEFF[notepad2]\r\n[Settings]\r\nSaveRecentFiles=1\r\n[Recent Files]\r\n";
  WCHAR path[MAX_PATH_LONG];
  HANDLE handle;
  DWORD written = 0;
  DWORD bytes = (DWORD)(wcslen(text) * sizeof(WCHAR));

  swprintf_s(path,_countof(path),L"%ls\\notepad2.ini",folder);
  handle = CreateFileW(path,GENERIC_WRITE,0,NULL,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
  if (handle == INVALID_HANDLE_VALUE)
    return FALSE;

  if (!WriteFile(handle,text,bytes,&written,NULL) || written != bytes) {
    CloseHandle(handle);
    return FALSE;
  }
  CloseHandle(handle);
  return TRUE;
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

// Opens the recent-files dialog, moves the selection down iDown times and
// confirms it. The dialog closes before the background load is submitted, so
// the caller can watch the title.
static BOOL OpenThroughRecent(HWND main,DWORD pid,int iDown)
{
  HWND dialog = NULL;
  HWND list;
  int i;

  if (!PostMessageW(main,WM_COMMAND,IDM_FILE_RECENT,0) ||
      !WaitForWindow(pid,TRUE,&dialog))
    return FALSE;

  list = FindWindowExW(dialog,NULL,L"SysListView32",NULL);
  if (list == NULL) {
    PostMessageW(dialog,WM_COMMAND,IDCANCEL,0);
    return FALSE;
  }

  if (!WaitForListItems(list,iDown + 1)) {
    PostMessageW(dialog,WM_COMMAND,IDCANCEL,0);
    return FALSE;
  }

  for (i = 0; i < iDown; i++) {
    SendMessageW(list,WM_KEYDOWN,VK_DOWN,0);
    SendMessageW(list,WM_KEYUP,VK_DOWN,0);
  }

  // The key presses move the selection only when the list has the focus, which
  // depends on the dialog's initialization timing; select the entry explicitly
  // when they did not.
  if (SendMessageW(list,LVM_GETSELECTEDCOUNT,(WPARAM)-1,0) == 0) {
    LVITEMW item;
    ZeroMemory(&item,sizeof(item));
    item.mask = LVIF_STATE;
    item.state = LVIS_SELECTED | LVIS_FOCUSED;
    item.stateMask = LVIS_SELECTED | LVIS_FOCUSED;
    SendMessageW(list,LVM_SETITEMSTATE,(WPARAM)iDown,(LPARAM)&item);
  }

  SendMessageW(dialog,WM_COMMAND,IDOK,0);
  return WaitForClose(dialog);
}

static BOOL RunOnce(const WCHAR *folder,const WCHAR *executable,
                    const WCHAR *file,const WCHAR *title)
{
  PROCESS_INFORMATION process;
  HWND main = NULL;
  BOOL ok = FALSE;

  if (StartApplication(folder,executable,file,&process,&main))
    ok = WaitForTitleContaining(main,title) && StopApplication(&process,main);

  if (process.hProcess != NULL) {
    if (WaitForSingleObject(process.hProcess,0) != WAIT_OBJECT_0)
      TerminateProcess(process.hProcess,1);
    WaitForSingleObject(process.hProcess,5000);
    CloseHandle(process.hThread);
    CloseHandle(process.hProcess);
  }

  return ok;
}

int wmain(void)
{
  WCHAR application[MAX_PATH];
  WCHAR folder[MAX_PATH_LONG];
  WCHAR executable[MAX_PATH_LONG];
  WCHAR first[MAX_PATH_LONG];
  WCHAR second[MAX_PATH_LONG];
  WCHAR deep[MAX_PATH_LONG];
  WCHAR deepFile[MAX_PATH_LONG];
  WCHAR deepName[MAX_PATH_LONG];
  WCHAR *fileName;
  HWND main = NULL;
  PROCESS_INFORMATION process;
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
  swprintf_s(first,_countof(first),L"%ls\\first.txt",folder);
  swprintf_s(second,_countof(second),L"%ls\\second.txt",folder);

  BuildDeepPath(folder,deep,_countof(deep));
  swprintf_s(deepFile,_countof(deepFile),L"%ls\\deep-target.txt",deep);
  fileName = wcsrchr(deepFile,L'\\');
  wcscpy_s(deepName,_countof(deepName),(fileName != NULL) ? fileName + 1 : deepFile);

  if (wcslen(deepFile) <= MAX_PATH) {
    wprintf(L"FAIL: the test path is not longer than MAX_PATH\n");
    RemoveTree(folder);
    return 1;
  }

  if (!CopyFileW(application,executable,FALSE) ||
      !WriteTestFile(folder,L"first.txt","first file\r\n") ||
      !WriteTestFile(folder,L"second.txt","second file\r\n") ||
      !WriteSettingsFile(folder) ||
      !PathCreateDirectoryTree(deep)) {
    wprintf(L"FAIL: could not prepare the test folder\n");
    RemoveTree(folder);
    return 1;
  }

  {
    HANDLE handle = PathCreateFile(deepFile,GENERIC_WRITE,FILE_SHARE_READ,NULL,
                                   CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
    DWORD written = 0;

    if (handle == INVALID_HANDLE_VALUE) {
      wprintf(L"FAIL: could not create the deep file (error %lu)\n",GetLastError());
      RemoveTree(folder);
      return 1;
    }
    WriteFile(handle,"deep file payload\r\n",18,&written,NULL);
    CloseHandle(handle);
  }

  // Two runs store first.txt and then the deep file in the recent list.
  wprintf(L"Storing first.txt and the deep file in the recent list ... ");
  fflush(stdout);
  if (!RunOnce(folder,executable,first,L"first.txt") ||
      !RunOnce(folder,executable,deepFile,deepName)) {
    wprintf(L"FAIL: the recent list could not be seeded\n");
    RemoveTree(folder);
    return 1;
  }
  wprintf(L"ok\n");

  // Third run: second.txt is current; the list is [second, deep, first].
  wprintf(L"Launching with second.txt ... ");
  fflush(stdout);
  if (!StartApplication(folder,executable,second,&process,&main)) {
    wprintf(L"FAIL: the application did not start\n");
    if (process.hProcess != NULL) {
      TerminateProcess(process.hProcess,1);
      WaitForSingleObject(process.hProcess,5000);
      CloseHandle(process.hThread);
      CloseHandle(process.hProcess);
    }
    RemoveTree(folder);
    return 1;
  }
  if (!WaitForTitleContaining(main,L"second.txt")) {
    wprintf(L"FAIL: second.txt did not load\n");
    ok = FALSE;
    goto cleanup;
  }
  wprintf(L"ok\n");

  wprintf(L"Opening the deep file through the recent list ... ");
  fflush(stdout);
  if (!OpenThroughRecent(main,process.dwProcessId,1)) {
    wprintf(L"FAIL: the recent-files dialog did not confirm\n");
    ok = FALSE;
    goto cleanup;
  }
  if (!WaitForTitleContaining(main,deepName)) {
    wprintf(L"FAIL: the deep file was not opened in the background\n");
    ok = FALSE;
    goto cleanup;
  }
  if (WaitForSingleObject(process.hProcess,0) == WAIT_OBJECT_0) {
    wprintf(L"FAIL: the application exited while loading\n");
    ok = FALSE;
    goto cleanup;
  }
  wprintf(L"ok\n");

  // The list is now [deep, second, first].
  wprintf(L"Opening first.txt through the recent list ... ");
  fflush(stdout);
  if (!OpenThroughRecent(main,process.dwProcessId,2)) {
    wprintf(L"FAIL: the recent-files dialog did not confirm\n");
    ok = FALSE;
    goto cleanup;
  }
  if (!WaitForTitleContaining(main,L"first.txt")) {
    wprintf(L"FAIL: first.txt was not opened in the background\n");
    ok = FALSE;
    goto cleanup;
  }
  wprintf(L"ok\n");

  // The list is now [first, deep, second]; close while the read may still be
  // running. The window must join the job and exit cleanly either way.
  wprintf(L"Closing while the deep file is loading ... ");
  fflush(stdout);
  if (!OpenThroughRecent(main,process.dwProcessId,1)) {
    wprintf(L"FAIL: the recent-files dialog did not confirm\n");
    ok = FALSE;
    goto cleanup;
  }
  PostMessageW(main,WM_CLOSE,0,0);
  if (WaitForSingleObject(process.hProcess,TIMEOUT_MS) != WAIT_OBJECT_0) {
    wprintf(L"FAIL: the application did not close during a load\n");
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

  if (!RemoveTree(folder)) {
    wprintf(L"FAIL: could not remove %ls\n",folder);
    ok = FALSE;
  }

  return ok ? 0 : 1;
}
