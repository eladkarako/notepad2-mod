// Embedded configuration integration test.
//
// Launches the built application with -f pointing at a settings file that does
// not exist yet, triggers "Save Settings Now", and checks the file the
// application creates. A missing settings file must be seeded from the default
// configuration embedded as an RCDATA resource, not from a bare [notepad2]
// header.
//
// The check relies on ShellAppUserModelID=Notepad2 and ShellUseSystemMRU=1:
// both keys exist only in the embedded configuration, the application never
// writes them back, and the built-in defaults differ (the application falls
// back to "(default)" without an ini file).
//
// The application under test is taken from NP2_TEST_EXE, or from
// bin/x64/Release/notepad2_x64.exe relative to the repository root. The test exits
// with 77 (skip) when no executable is available.

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <wchar.h>

#include "resource.h"

#pragma comment(lib, "user32.lib")

#define EXIT_SKIP 77
#define APP_CLASS L"Notepad2U"
#define DIALOG_CLASS L"#32770"
#define TIMEOUT_MS 8000

typedef struct {
  DWORD pid;
  HWND hwnd;
} WindowSearch;

static int g_checks = 0;

static BOOL Check(BOOL condition,const WCHAR *message)
{
  g_checks++;
  if (condition)
    return TRUE;

  wprintf(L"FAIL: %ls\n",message);
  return FALSE;
}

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

static BOOL WaitForFile(const WCHAR *path)
{
  DWORD waited = 0;

  for (;;) {
    if (GetFileAttributesW(path) != INVALID_FILE_ATTRIBUTES)
      return TRUE;
    if (waited >= TIMEOUT_MS)
      return FALSE;
    Sleep(100);
    waited += 100;
  }
}

static void DescribeExitCode(DWORD code)
{
  wprintf(L"    process exited with code 0x%08lX\n",code);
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

  swprintf_s(folder,count,L"%lsnotepad2-config-test-%lu-%lu",
             tempPath,GetCurrentProcessId(),GetTickCount());
  return CreateDirectoryW(folder,NULL) != 0;
}

static BOOL ReadTextFile(const WCHAR *path,WCHAR *buffer,size_t count)
{
  HANDLE file;
  DWORD size;
  DWORD read = 0;

  file = CreateFileW(path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,NULL,
                     OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
  if (file == INVALID_HANDLE_VALUE)
    return FALSE;

  size = GetFileSize(file,NULL);
  if (size == INVALID_FILE_SIZE || size < 2 || (size & 1) != 0 ||
      size / sizeof(WCHAR) >= count) {
    CloseHandle(file);
    return FALSE;
  }

  if (!ReadFile(file,buffer,size,&read,NULL) || read != size) {
    CloseHandle(file);
    return FALSE;
  }

  CloseHandle(file);
  buffer[read / sizeof(WCHAR)] = L'\0';
  return TRUE;
}

static void RemoveTestFolder(const WCHAR *folder)
{
  WCHAR path[MAX_PATH * 2];

  swprintf_s(path,_countof(path),L"%ls\\notepad2.ini",folder);
  DeleteFileW(path);
  RemoveDirectoryW(folder);
}

int wmain(void)
{
  WCHAR application[MAX_PATH];
  WCHAR folder[MAX_PATH];
  WCHAR iniFile[MAX_PATH];
  WCHAR commandLine[MAX_PATH * 3];
  WCHAR text[8192];
  WCHAR *content;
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

  swprintf_s(iniFile,_countof(iniFile),L"%ls\\notepad2.ini",folder);
  swprintf_s(commandLine,_countof(commandLine),L"\"%ls\" -n -f \"%ls\"",
             application,iniFile);

  ZeroMemory(&startup,sizeof(startup));
  ZeroMemory(&process,sizeof(process));
  startup.cb = sizeof(startup);

  wprintf(L"Launching %ls\n",application);
  if (!CreateProcessW(application,commandLine,NULL,NULL,FALSE,0,NULL,
                      folder,&startup,&process)) {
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

  // An explicit -f settings file that does not exist yet is only created on
  // demand; the implicit file next to the executable is created at startup.
  wprintf(L"Saving settings ... ");
  fflush(stdout);
  if (!PostMessageW(main,WM_COMMAND,(WPARAM)IDM_VIEW_SAVESETTINGSNOW,0)) {
    wprintf(L"\nFAIL: could not post the save command\n");
    ok = FALSE;
    goto cleanup;
  }

  if (!WaitForWindow(process.dwProcessId,TRUE,&dialog)) {
    wprintf(L"\nFAIL: the confirmation dialog did not appear\n");
    ok = FALSE;
    goto cleanup;
  }

  if (!WaitForFile(iniFile)) {
    wprintf(L"\nFAIL: the settings file was not created\n");
    ok = FALSE;
    goto cleanup;
  }
  wprintf(L"ok\n");

  if (!Check(ReadTextFile(iniFile,text,_countof(text)),L"the settings file is not valid UTF-16 text"))
    ok = FALSE;
  else {
    content = (text[0] == 0xFEFF) ? text + 1 : text;

    if (!Check(text[0] == 0xFEFF,L"the settings file has no UTF-16 byte order mark"))
      ok = FALSE;
    if (!Check(wcsstr(content,L"[notepad2]") != NULL,L"the [notepad2] header is missing"))
      ok = FALSE;
    if (!Check(wcsstr(content,L"[Settings]") != NULL && wcsstr(content,L"SaveSettings=1") != NULL,
               L"the [Settings] section from the embedded configuration is missing"))
      ok = FALSE;
    if (!Check(wcsstr(content,L"ShellAppUserModelID=Notepad2") != NULL,
               L"ShellAppUserModelID from the embedded configuration is missing"))
      ok = FALSE;
    if (!Check(wcsstr(content,L"ShellUseSystemMRU=1") != NULL,
               L"ShellUseSystemMRU from the embedded configuration is missing"))
      ok = FALSE;
    if (!Check(wcsstr(content,L"[Recent Find]") != NULL && wcsstr(content,L"[Recent Replace]") != NULL,
               L"the embedded MRU sections are missing"))
      ok = FALSE;
  }

cleanup:
  if (dialog != NULL)
    PostMessageW(dialog,WM_COMMAND,IDOK,0);

  if (main != NULL)
    PostMessageW(main,WM_CLOSE,0,0);

  if (WaitForSingleObject(process.hProcess,5000) != WAIT_OBJECT_0) {
    TerminateProcess(process.hProcess,1);
    WaitForSingleObject(process.hProcess,5000);
  }
  else {
    GetExitCodeProcess(process.hProcess,&exitCode);
    if (ok && exitCode != 0) {
      wprintf(L"FAIL: the application closed with a non-zero exit code\n");
      DescribeExitCode(exitCode);
      ok = FALSE;
    }
  }

  CloseHandle(process.hThread);
  CloseHandle(process.hProcess);
  RemoveTestFolder(folder);

  if (ok && g_checks > 0)
    wprintf(L"ok   %d embedded configuration check(s) passed\n",g_checks);

  return ok ? 0 : 1;
}
