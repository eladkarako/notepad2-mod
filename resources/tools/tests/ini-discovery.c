// Settings file discovery integration test.
//
// Launches the real application from a folder that has no settings file and
// checks two related behaviours:
//
//   1. Renaming the executable derives the settings file name from the
//      executable (`notepad2_release_x64.exe` -> `notepad2_release_x64.ini`),
//      seeds it from the embedded minimal configuration on first run, and
//      persists changes made in that session (MenuIcons=1) when it exits.
//   2. A stale `notepad2.ini` on PATH is never used for the implicit settings
//      file; a fresh copy of `notepad2.exe` creates its own `notepad2.ini`
//      next to the executable instead, leaving the PATH copy untouched.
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
#include "resource.h"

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

static BOOL WriteBytes(const WCHAR *path,const void *data,DWORD size)
{
  HANDLE handle;
  DWORD written = 0;

  handle = CreateFileW(path,GENERIC_WRITE,0,NULL,CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
  if (handle == INVALID_HANDLE_VALUE)
    return FALSE;

  if (!WriteFile(handle,data,size,&written,NULL) || written != size) {
    CloseHandle(handle);
    return FALSE;
  }
  CloseHandle(handle);
  return TRUE;
}

static BOOL WriteUnicodeFile(const WCHAR *path,const WCHAR *text)
{
  DWORD cch = (DWORD)wcslen(text);
  DWORD size = (DWORD)(((size_t)cch * sizeof(WCHAR)) + sizeof(WCHAR));
  BYTE *buffer = (BYTE *)malloc(size);
  BOOL ok;

  if (buffer == NULL)
    return FALSE;

  ((WCHAR *)buffer)[0] = 0xFEFF;
  memcpy(buffer + sizeof(WCHAR),text,(size_t)cch * sizeof(WCHAR));
  ok = WriteBytes(path,buffer,size);
  free(buffer);
  return ok;
}

static BOOL ReadWholeFile(const WCHAR *path,char **data,DWORD *size)
{
  HANDLE handle;
  DWORD length;
  DWORD read = 0;
  char *buffer;

  handle = CreateFileW(path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,
                       NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
  if (handle == INVALID_HANDLE_VALUE)
    return FALSE;

  length = GetFileSize(handle,NULL);
  if (length == INVALID_FILE_SIZE || length == 0) {
    CloseHandle(handle);
    return FALSE;
  }

  buffer = (char *)malloc((size_t)length + 2);
  if (buffer == NULL) {
    CloseHandle(handle);
    return FALSE;
  }

  if (!ReadFile(handle,buffer,length,&read,NULL) || read != length) {
    free(buffer);
    CloseHandle(handle);
    return FALSE;
  }
  CloseHandle(handle);

  buffer[length] = '\0';
  buffer[length + 1] = '\0';
  *data = buffer;
  *size = length;
  return TRUE;
}

static BOOL ContainsText(const WCHAR *text,const WCHAR *needle)
{
  return wcsstr(text,needle) != NULL;
}

// Read a UTF-16 LE settings file and check its content. The file must start
// with the byte order mark the application writes.
static BOOL SettingsContain(const WCHAR *path,const WCHAR *needle)
{
  char *raw = NULL;
  DWORD size = 0;
  WCHAR *text;
  BOOL ok;

  if (!ReadWholeFile(path,&raw,&size))
    return FALSE;
  if (size < 2 || (size & 1) != 0 ||
      (unsigned char)raw[0] != 0xFF || (unsigned char)raw[1] != 0xFE) {
    free(raw);
    return FALSE;
  }

  text = (WCHAR *)(raw + 2);
  ok = ContainsText(text,needle);
  free(raw);
  return ok;
}

static BOOL SameFileContent(const WCHAR *path,const char *expected,DWORD expectedSize)
{
  char *raw = NULL;
  DWORD size = 0;
  BOOL ok;

  if (!ReadWholeFile(path,&raw,&size))
    return FALSE;

  ok = (size == expectedSize && memcmp(raw,expected,size) == 0);
  free(raw);
  return ok;
}

static BOOL CreateTestFolder(WCHAR *folder,size_t count)
{
  WCHAR tempPath[MAX_PATH];
  DWORD length = GetTempPathW(_countof(tempPath),tempPath);
  if (length == 0 || length >= _countof(tempPath))
    return FALSE;

  swprintf_s(folder,count,L"%lsnotepad2-ini-discovery-%lu-%lu",
             tempPath,GetCurrentProcessId(),GetTickCount());
  return CreateDirectoryW(folder,NULL) != 0;
}

static BOOL CreateDirectoryPath(const WCHAR *path)
{
  return CreateDirectoryW(path,NULL) != 0 ||
         GetLastError() == ERROR_ALREADY_EXISTS;
}

static void RemoveTree(const WCHAR *folder)
{
  WCHAR search[MAX_PATH_LONG];
  WCHAR child[MAX_PATH_LONG];
  WIN32_FIND_DATAW data;
  HANDLE find;

  swprintf_s(search,_countof(search),L"%ls\\*",folder);
  find = FindFirstFileW(search,&data);
  if (find != INVALID_HANDLE_VALUE) {
    do {
      if (lstrcmpW(data.cFileName,L".") == 0 || lstrcmpW(data.cFileName,L"..") == 0)
        continue;
      swprintf_s(child,_countof(child),L"%ls\\%ls",folder,data.cFileName);
      if (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
        RemoveTree(child);
      else {
        SetFileAttributesW(child,FILE_ATTRIBUTE_NORMAL);
        DeleteFileW(child);
      }
    } while (FindNextFileW(find,&data));
    FindClose(find);
  }
  RemoveDirectoryW(folder);
}

static BOOL SetPathPrefix(const WCHAR *folder,WCHAR *saved,size_t savedCount)
{
  WCHAR newPath[MAX_PATH_LONG];
  DWORD length = GetEnvironmentVariableW(L"PATH",saved,(DWORD)savedCount);
  if (length == 0 || length >= savedCount)
    return FALSE;
  swprintf_s(newPath,_countof(newPath),L"%ls;%ls",folder,saved);
  return SetEnvironmentVariableW(L"PATH",newPath) != 0;
}

static void RestorePath(const WCHAR *saved)
{
  SetEnvironmentVariableW(L"PATH",saved);
}

static BOOL RunApplication(const WCHAR *folder,const WCHAR *executable,
                           const WCHAR *extraCommand,BOOL toggleMenuIcons,
                           BOOL *ran)
{
  WCHAR commandLine[MAX_PATH_LONG];
  STARTUPINFOW startup;
  PROCESS_INFORMATION process;
  HWND main = NULL;
  DWORD exitCode = 0;
  BOOL ok = TRUE;

  swprintf_s(commandLine,_countof(commandLine),L"\"%ls\" -n %ls",
             executable,extraCommand);
  ZeroMemory(&startup,sizeof(startup));
  ZeroMemory(&process,sizeof(process));
  startup.cb = sizeof(startup);

  if (!CreateProcessW(executable,commandLine,NULL,NULL,FALSE,0,NULL,folder,&startup,&process)) {
    wprintf(L"FAIL: the application did not start (error %lu)\n",GetLastError());
    *ran = FALSE;
    return FALSE;
  }
  *ran = TRUE;
  WaitForInputIdle(process.hProcess,5000);

  if (!WaitForMainWindow(process.dwProcessId,&main)) {
    wprintf(L"FAIL: the main window did not appear\n");
    ok = FALSE;
  }

  if (ok && toggleMenuIcons) {
    if (!PostMessageW(main,WM_COMMAND,IDM_VIEW_MENUICONS,0)) {
      wprintf(L"FAIL: could not post the menu icons command\n");
      ok = FALSE;
    }
    Sleep(200);
  }

  if (ok && !PostMessageW(main,WM_CLOSE,0,0)) {
    wprintf(L"FAIL: could not post the close command\n");
    ok = FALSE;
  }

  if (ok && WaitForSingleObject(process.hProcess,TIMEOUT_MS) != WAIT_OBJECT_0) {
    wprintf(L"FAIL: the application did not close\n");
    ok = FALSE;
  }

  if (ok) {
    GetExitCodeProcess(process.hProcess,&exitCode);
    if (exitCode != 0) {
      wprintf(L"FAIL: the application exited with code %lu\n",exitCode);
      ok = FALSE;
    }
  }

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
  static const WCHAR decoyText[] = L"[Settings]\r\nTabWidth=9\r\nMenuIcons=1\r\n";
  WCHAR application[MAX_PATH];
  WCHAR root[MAX_PATH];
  WCHAR appDir[MAX_PATH];
  WCHAR decoyDir[MAX_PATH];
  WCHAR executable[MAX_PATH_LONG];
  WCHAR decoy[MAX_PATH];
  WCHAR localIni[MAX_PATH_LONG];
  WCHAR savedPath[MAX_PATH_LONG];
  char *decoyExpected = NULL;
  DWORD decoySize = 0;
  BOOL hasSavedPath = FALSE;
  BOOL ran = FALSE;
  BOOL ok = TRUE;

  if (!FindApplicationPath(application,_countof(application))) {
    wprintf(L"SKIP: application not built (set NP2_TEST_EXE to override)\n");
    return EXIT_SKIP;
  }

  if (!CreateTestFolder(root,_countof(root))) {
    wprintf(L"FAIL: could not create the temporary folder\n");
    return 1;
  }

  swprintf_s(appDir,_countof(appDir),L"%ls\\app",root);
  swprintf_s(decoyDir,_countof(decoyDir),L"%ls\\decoy",root);
  if (!CreateDirectoryPath(appDir) || !CreateDirectoryPath(decoyDir)) {
    wprintf(L"FAIL: could not create the test subfolders\n");
    RemoveTree(root);
    return 1;
  }

  swprintf_s(decoy,_countof(decoy),L"%ls\\notepad2.ini",decoyDir);
  if (!WriteUnicodeFile(decoy,decoyText) ||
      !ReadWholeFile(decoy,&decoyExpected,&decoySize)) {
    wprintf(L"FAIL: could not create the PATH settings file\n");
    ok = FALSE;
    goto cleanup;
  }

  if (!SetPathPrefix(decoyDir,savedPath,_countof(savedPath))) {
    wprintf(L"FAIL: could not prepare PATH\n");
    ok = FALSE;
    goto cleanup;
  }
  hasSavedPath = TRUE;

  // 1. A renamed executable must create and use its own settings file.
  swprintf_s(executable,_countof(executable),L"%ls\\notepad2_release_x64.exe",appDir);
  if (!CopyFileW(application,executable,FALSE)) {
    wprintf(L"FAIL: could not copy the renamed application\n");
    ok = FALSE;
    goto cleanup;
  }

  wprintf(L"Renamed executable ... ");
  fflush(stdout);
  if (!RunApplication(appDir,executable,L"",TRUE,&ran) || !ran) {
    ok = FALSE;
    goto cleanup;
  }
  swprintf_s(localIni,_countof(localIni),L"%ls\\notepad2_release_x64.ini",appDir);
  if (!SettingsContain(localIni,L"TabWidth=4") ||
      !SettingsContain(localIni,L"MenuIcons=1")) {
    wprintf(L"FAIL: notepad2_release_x64.ini was not seeded or did not save MenuIcons\n");
    ok = FALSE;
    goto cleanup;
  }
  if (!SameFileContent(decoy,decoyExpected,decoySize)) {
    wprintf(L"FAIL: the PATH settings file was modified\n");
    ok = FALSE;
    goto cleanup;
  }
  wprintf(L"ok\n");

  // 2. The default executable name must not fall back to a PATH copy either.
  swprintf_s(executable,_countof(executable),L"%ls\\notepad2.exe",appDir);
  if (!CopyFileW(application,executable,FALSE)) {
    wprintf(L"FAIL: could not copy the application\n");
    ok = FALSE;
    goto cleanup;
  }
  swprintf_s(localIni,_countof(localIni),L"%ls\\notepad2.ini",appDir);
  DeleteFileW(localIni);

  wprintf(L"Default executable with PATH copy ... ");
  fflush(stdout);
  if (!RunApplication(appDir,executable,L"",FALSE,&ran) || !ran) {
    ok = FALSE;
    goto cleanup;
  }
  if (!SettingsContain(localIni,L"TabWidth=4") ||
      !SettingsContain(localIni,L"MenuIcons=0")) {
    wprintf(L"FAIL: notepad2.ini next to the executable was not created from the embedded defaults\n");
    ok = FALSE;
    goto cleanup;
  }
  if (!SameFileContent(decoy,decoyExpected,decoySize)) {
    wprintf(L"FAIL: the PATH settings file was used for notepad2.exe\n");
    ok = FALSE;
    goto cleanup;
  }
  wprintf(L"ok\n");

cleanup:
  if (hasSavedPath)
    RestorePath(savedPath);
  free(decoyExpected);
  RemoveTree(root);
  return ok ? 0 : 1;
}
