// Dialog lifecycle integration test.
//
// Launches the built application and opens/closes the modal dialogs that used
// to crash with STATUS_STACK_OVERFLOW (0xC00000FD) when they were dismissed.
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

enum CloseAction {
  CLOSE_CANCEL,
  CLOSE_OK,
  CLOSE_WINDOW
};

typedef struct {
  UINT command;
  const WCHAR *name;
  int closeAction;
} DialogCase;

static const DialogCase g_cases[] = {
  { 40500, L"About",                        CLOSE_CANCEL },
  { 40500, L"About (OK)",                   CLOSE_OK },
  { 40500, L"About (WM_CLOSE)",             CLOSE_WINDOW },
  { 40009, L"Open With",                    CLOSE_CANCEL },
  { 40010, L"Run",                          CLOSE_CANCEL },
  { 40017, L"Open Favorites",               CLOSE_CANCEL },
  { 40107, L"Default Encoding",             CLOSE_CANCEL },
  { 40321, L"Column Wrap",                  CLOSE_CANCEL },
  { 40327, L"Enclose Selection",            CLOSE_CANCEL },
  { 40336, L"Modify Lines",                 CLOSE_CANCEL },
  { 40337, L"Sort",                         CLOSE_CANCEL },
  { 40338, L"Align",                        CLOSE_CANCEL },
  { 40348, L"Insert Tag",                   CLOSE_CANCEL },
  { 40418, L"Tab Settings",                 CLOSE_CANCEL },
  { 40419, L"Word Wrap Settings",           CLOSE_CANCEL },
  { 40420, L"Long Line Settings",           CLOSE_CANCEL },
  { 40429, L"Change Notify",                CLOSE_CANCEL },
  { 40471, L"Date-Time Format",             CLOSE_CANCEL },
  { 40471, L"Date-Time Format (OK)",        CLOSE_OK },
  { 40472, L"DPI Scaling",                  CLOSE_CANCEL },
  { 40472, L"DPI Scaling (OK)",             CLOSE_OK },
};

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

static void DescribeExitCode(DWORD code)
{
  if (code == 0xC00000FDUL) {
    wprintf(L"    process exited with STATUS_STACK_OVERFLOW (0x%08lX)\n",code);
  }
  else {
    wprintf(L"    process exited with code 0x%08lX\n",code);
  }
}

static BOOL CheckProcessAlive(HANDLE process,const WCHAR *stage)
{
  DWORD code = 0;
  if (WaitForSingleObject(process,0) != WAIT_OBJECT_0)
    return TRUE;

  GetExitCodeProcess(process,&code);
  wprintf(L"FAIL: application died during %ls\n",stage);
  DescribeExitCode(code);
  return FALSE;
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

  swprintf_s(folder,count,L"%lsnotepad2-dialog-test-%lu-%lu",
             tempPath,GetCurrentProcessId(),GetTickCount());
  return CreateDirectoryW(folder,NULL) != 0;
}

static BOOL CopyApplication(const WCHAR *source,const WCHAR *folder,WCHAR *target,size_t count)
{
  swprintf_s(target,count,L"%ls\\notepad2.exe",folder);
  return CopyFileW(source,target,FALSE) != 0;
}

static void RemoveTestFolder(const WCHAR *folder)
{
  WCHAR path[MAX_PATH * 2];

  swprintf_s(path,_countof(path),L"%ls\\notepad2.exe",folder);
  DeleteFileW(path);
  RemoveDirectoryW(folder);
}

static BOOL RunDialogCase(HANDLE process,DWORD pid,HWND main,const DialogCase *test)
{
  HWND dialog = NULL;

  wprintf(L"  %-24ls ... ",test->name);
  fflush(stdout);

  if (!PostMessageW(main,WM_COMMAND,(WPARAM)test->command,0)) {
    wprintf(L"FAIL: could not post command %u\n",test->command);
    return FALSE;
  }

  if (!WaitForWindow(pid,TRUE,&dialog)) {
    wprintf(L"FAIL: dialog did not appear\n");
    return FALSE;
  }

  switch (test->closeAction) {
    case CLOSE_OK:
      PostMessageW(dialog,WM_COMMAND,IDOK,0);
      break;
    case CLOSE_WINDOW:
      PostMessageW(dialog,WM_CLOSE,0,0);
      break;
    case CLOSE_CANCEL:
    default:
      PostMessageW(dialog,WM_COMMAND,IDCANCEL,0);
      break;
  }

  if (!WaitForClose(dialog)) {
    wprintf(L"FAIL: dialog did not close\n");
    return FALSE;
  }

  Sleep(200);
  if (!CheckProcessAlive(process,test->name))
    return FALSE;

  wprintf(L"ok\n");
  return TRUE;
}

int wmain(void)
{
  WCHAR application[MAX_PATH];
  WCHAR folder[MAX_PATH];
  WCHAR executable[MAX_PATH];
  WCHAR commandLine[MAX_PATH * 2];
  HWND main = NULL;
  STARTUPINFOW startup;
  PROCESS_INFORMATION process;
  BOOL ok = TRUE;
  DWORD exitCode = 0;
  size_t failed = 0;

  if (!FindApplicationPath(application,_countof(application))) {
    wprintf(L"SKIP: application not built (set NP2_TEST_EXE to override)\n");
    return EXIT_SKIP;
  }

  if (!CreateTestFolder(folder,_countof(folder))) {
    wprintf(L"FAIL: could not create a temporary folder\n");
    return 1;
  }

  if (!CopyApplication(application,folder,executable,_countof(executable))) {
    wprintf(L"FAIL: could not copy the application to %ls\n",folder);
    RemoveTestFolder(folder);
    return 1;
  }

  swprintf_s(commandLine,_countof(commandLine),L"\"%ls\" -n -f0",executable);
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

  for (size_t index = 0; index < _countof(g_cases); index++) {
    if (!RunDialogCase(process.hProcess,process.dwProcessId,main,&g_cases[index])) {
      ok = FALSE;
      failed++;
    }
    if (!CheckProcessAlive(process.hProcess,L"the dialog sequence")) {
      ok = FALSE;
      failed++;
      break;
    }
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
    wprintf(L"%lu dialog case(s) failed.\n",(unsigned long)failed);
    if (WaitForSingleObject(process.hProcess,0) != WAIT_OBJECT_0)
      TerminateProcess(process.hProcess,1);
  }

  CloseHandle(process.hThread);
  CloseHandle(process.hProcess);
  RemoveTestFolder(folder);
  return ok ? 0 : 1;
}

