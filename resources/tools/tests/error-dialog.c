// Error reporting integration test.
//
// Launches the application with a file that cannot be created and checks the
// resulting message box:
//   * it names the file,
//   * it contains more than the base sentence, i.e. the captured cause was
//     appended (the old code formatted an uninitialised buffer here),
//   * dismissing it does not take the process down.
//
// The application under test is taken from NP2_TEST_EXE, or from
// bin/x64/Release/notepad2_x64.exe relative to the repository root. The test exits
// with 77 (skip) when no executable is available.

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <wchar.h>

#define EXIT_SKIP 77
#define APP_CLASS L"Notepad2U"
#define DIALOG_CLASS L"#32770"
#define TIMEOUT_MS 8000

#pragma comment(lib, "user32.lib")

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

static BOOL WaitForClose(HWND hwnd)
{
  DWORD waited = 0;
  while (IsWindow(hwnd)) {
    if (waited >= TIMEOUT_MS)
      return FALSE;
    Sleep(100);
    waited += 100;
  }
  return TRUE;
}

typedef struct {
  WCHAR *buffer;
  size_t count;
} TextCollector;

static BOOL CALLBACK CollectChildProc(HWND hwnd,LPARAM lParam)
{
  TextCollector *collector = (TextCollector *)lParam;
  WCHAR className[64];
  WCHAR text[1024];

  className[0] = L'\0';
  GetClassNameW(hwnd,className,_countof(className));
  if (lstrcmpW(className,L"Static") != 0)
    return TRUE;

  text[0] = L'\0';
  GetWindowTextW(hwnd,text,_countof(text));
  if (text[0] == L'\0')
    return TRUE;

  if (collector->buffer[0] != L'\0')
    wcsncat_s(collector->buffer,collector->count,L"\n",_TRUNCATE);
  wcsncat_s(collector->buffer,collector->count,text,_TRUNCATE);
  return TRUE;
}

// Collect the text of all static controls in a message box.
static void CollectDialogText(HWND dialog,WCHAR *buffer,size_t count)
{
  TextCollector collector;

  collector.buffer = buffer;
  collector.count = count;
  buffer[0] = L'\0';
  EnumChildWindows(dialog,CollectChildProc,(LPARAM)&collector);
}

static size_t CountLines(const WCHAR *text)
{
  size_t lines = 1;
  while (*text != L'\0') {
    if (*text == L'\n')
      lines++;
    text++;
  }
  return lines;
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

  swprintf_s(folder,count,L"%lsnotepad2-error-test-%lu-%lu",
             tempPath,GetCurrentProcessId(),GetTickCount());
  return CreateDirectoryW(folder,NULL) != 0;
}

static void RemoveTestFolder(const WCHAR *folder)
{
  WCHAR path[MAX_PATH * 2];

  swprintf_s(path,_countof(path),L"%ls\\notepad2.exe",folder);
  DeleteFileW(path);
  RemoveDirectoryW(folder);
}

int wmain(void)
{
  WCHAR application[MAX_PATH];
  WCHAR folder[MAX_PATH];
  WCHAR executable[MAX_PATH];
  WCHAR missing[MAX_PATH];
  WCHAR commandLine[MAX_PATH * 3];
  WCHAR dialogText[2048];
  STARTUPINFOW startup;
  PROCESS_INFORMATION process;
  HWND main = NULL;
  HWND dialog = NULL;
  BOOL ok = TRUE;
  DWORD exitCode = 0;

  if (!FindApplicationPath(application,_countof(application))) {
    wprintf(L"SKIP: application not built (set NP2_TEST_EXE to override)\n");
    return EXIT_SKIP;
  }

  if (!CreateTestFolder(folder,_countof(folder))) {
    wprintf(L"FAIL: could not create a temporary folder\n");
    return 1;
  }

  swprintf_s(executable,_countof(executable),L"%ls\\notepad2.exe",folder);
  if (!CopyFileW(application,executable,FALSE)) {
    wprintf(L"FAIL: could not copy the application (error %lu)\n",GetLastError());
    RemoveTestFolder(folder);
    return 1;
  }

  // A file below a directory that does not exist: creation must fail and the
  // message box must explain why.
  swprintf_s(missing,_countof(missing),L"%ls\\missing\\cannot-create.txt",folder);
  swprintf_s(commandLine,_countof(commandLine),L"\"%ls\" -n -f0 -q \"%ls\"",
             executable,missing);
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

  wprintf(L"  error dialog ... ");
  fflush(stdout);

  if (!WaitForWindow(process.dwProcessId,TRUE,&dialog)) {
    wprintf(L"FAIL: no error dialog appeared\n");
    ok = FALSE;
    goto cleanup;
  }

  CollectDialogText(dialog,dialogText,_countof(dialogText));

  if (wcsstr(dialogText,L"cannot-create.txt") == NULL) {
    wprintf(L"FAIL: dialog does not name the file\n    %ls\n",dialogText);
    ok = FALSE;
  }
  else if (CountLines(dialogText) < 2) {
    wprintf(L"FAIL: cause was not appended\n    %ls\n",dialogText);
    ok = FALSE;
  }
  else if (wcsstr(dialogText,L"missing") == NULL) {
    wprintf(L"FAIL: dialog lost the path detail\n    %ls\n",dialogText);
    ok = FALSE;
  }
  else {
    wprintf(L"ok\n");
  }

  PostMessageW(dialog,WM_CLOSE,0,0);
  if (!WaitForClose(dialog)) {
    wprintf(L"FAIL: error dialog did not close\n");
    ok = FALSE;
  }

  Sleep(200);
  if (WaitForSingleObject(process.hProcess,0) == WAIT_OBJECT_0) {
    GetExitCodeProcess(process.hProcess,&exitCode);
    wprintf(L"FAIL: application exited after the error dialog (0x%08lX)\n",exitCode);
    ok = FALSE;
  }

  if (ok) {
    HWND window = FindWindowForProcess(process.dwProcessId,FALSE);
    if (window != NULL) {
      main = window;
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
  }

cleanup:
  if (!ok) {
    if (dialog != NULL && IsWindow(dialog))
      PostMessageW(dialog,WM_COMMAND,IDOK,0);
    if (WaitForSingleObject(process.hProcess,0) != WAIT_OBJECT_0)
      TerminateProcess(process.hProcess,1);
  }

  CloseHandle(process.hThread);
  CloseHandle(process.hProcess);
  RemoveTestFolder(folder);
  return ok ? 0 : 1;
}
