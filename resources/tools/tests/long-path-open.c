// uses: PathHelper.c
//
// Long-path integration test.
//
// Creates a file in a directory tree longer than MAX_PATH, then starts the real
// application with that file on the command line. The application must load the
// file (its name appears in the window title) and survive being closed. This
// exercises the long-path wrappers together with the embedded longPathAware
// manifest.
//
// The application under test is taken from NP2_TEST_EXE, or from
// bin/x64/Release/notepad2_x64.exe relative to the repository root. The test exits
// with 77 (skip) when no executable is available.

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <wchar.h>
#include "PathHelper.h"

#pragma comment(lib, "user32.lib")

#define EXIT_SKIP 77
#define APP_CLASS L"Notepad2U"
#define TIMEOUT_MS 8000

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

int wmain(void)
{
  WCHAR application[MAX_PATH];
  WCHAR tempPath[MAX_PATH];
  WCHAR root[MAX_PATH_LONG];
  WCHAR deep[MAX_PATH_LONG];
  WCHAR file[MAX_PATH_LONG];
  WCHAR extended[MAX_PATH_LONG];
  WCHAR commandLine[MAX_PATH_LONG];
  WCHAR title[512];
  WCHAR suffix[64];
  WCHAR *fileName;
  STARTUPINFOW startup;
  PROCESS_INFORMATION process;
  HANDLE hFile;
  DWORD written = 0;
  HWND main = NULL;
  BOOL ok = FALSE;
  int i;

  if (!FindApplicationPath(application,_countof(application))) {
    wprintf(L"SKIP: application not built (set NP2_TEST_EXE to override)\n");
    return EXIT_SKIP;
  }

  if (GetTempPathW(_countof(tempPath),tempPath) == 0) {
    wprintf(L"FAIL: could not determine the temporary folder\n");
    return 1;
  }

  swprintf_s(suffix,_countof(suffix),L"np2-long-open-%lu-%lu",
             GetCurrentProcessId(),GetTickCount());
  wcscpy_s(root,_countof(root),tempPath);
  wcscat_s(root,_countof(root),suffix);

  wcscpy_s(deep,_countof(deep),root);
  for (i = 0; i < 10; i++)
    wcscat_s(deep,_countof(deep),L"\\abcdefghijklmnopqrstuvwxyz012345");

  swprintf_s(file,_countof(file),L"%ls\\long-path-open-%lu.txt",
             deep,GetCurrentProcessId());
  fileName = wcsrchr(file,L'\\');
  fileName = (fileName != NULL) ? fileName + 1 : file;

  wprintf(L"file length = %d\n",(int)wcslen(file));
  if (wcslen(file) <= MAX_PATH) {
    wprintf(L"FAIL: the test path is not longer than MAX_PATH\n");
    return 1;
  }

  if (!PathCreateDirectoryTree(deep)) {
    wprintf(L"FAIL: could not create the long directory tree (error %lu)\n",
            GetLastError());
    return 1;
  }

  hFile = PathCreateFile(file,GENERIC_WRITE,FILE_SHARE_READ,NULL,
                         CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
  if (hFile == INVALID_HANDLE_VALUE) {
    wprintf(L"FAIL: could not create %ls (error %lu)\n",file,GetLastError());
    RemoveTree(root);
    return 1;
  }
  WriteFile(hFile,"long path payload\r\n",18,&written,NULL);
  CloseHandle(hFile);
  wprintf(L"created %ls (%lu bytes)\n",file,written);

  swprintf_s(commandLine,_countof(commandLine),L"\"%ls\" -n -f0 \"%ls\"",
             application,file);

  ZeroMemory(&startup,sizeof(startup));
  ZeroMemory(&process,sizeof(process));
  startup.cb = sizeof(startup);

  wprintf(L"launching %ls\n",application);
  if (!CreateProcessW(application,commandLine,NULL,NULL,FALSE,0,NULL,
                      tempPath,&startup,&process)) {
    wprintf(L"FAIL: CreateProcess failed (error %lu)\n",GetLastError());
    PathToExtendedPath(file,extended,_countof(extended));
    DeleteFileW(extended);
    RemoveTree(root);
    return 1;
  }

  WaitForInputIdle(process.hProcess,5000);

  if (!WaitForMainWindow(process.dwProcessId,&main)) {
    wprintf(L"FAIL: the main window did not appear\n");
    goto cleanup;
  }

  title[0] = L'\0';
  GetWindowTextW(main,title,_countof(title));
  wprintf(L"window title: %ls\n",title);

  if (wcsstr(title,fileName) == NULL) {
    wprintf(L"FAIL: the title does not contain %ls\n",fileName);
    goto cleanup;
  }

  if (wcsstr(title,L"Untitled") != NULL || wcsstr(title,L"untitled") != NULL) {
    wprintf(L"FAIL: the application shows an untitled document\n");
    goto cleanup;
  }

  wprintf(L"ok   application loaded the long path\n");

  if (!PostMessageW(main,WM_CLOSE,0,0)) {
    wprintf(L"FAIL: could not close the application\n");
    goto cleanup;
  }

  if (WaitForSingleObject(process.hProcess,5000) != WAIT_OBJECT_0) {
    wprintf(L"FAIL: the application did not close\n");
    goto cleanup;
  }

  wprintf(L"ok   application closed cleanly\n");
  ok = TRUE;

cleanup:
  if (!ok && WaitForSingleObject(process.hProcess,0) != WAIT_OBJECT_0) {
    TerminateProcess(process.hProcess,1);
    WaitForSingleObject(process.hProcess,5000);
  }

  CloseHandle(process.hThread);
  CloseHandle(process.hProcess);

  PathToExtendedPath(file,extended,_countof(extended));
  DeleteFileW(extended);
  if (!RemoveTree(root)) {
    wprintf(L"FAIL: could not remove %ls\n",root);
    ok = FALSE;
  }

  return ok ? 0 : 1;
}
