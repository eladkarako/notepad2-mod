// uses: PathHelper.c
//
// Tests PathCreateProcessLong and PathIsDirectoryLong. A copy of this test
// program is placed in a directory beyond MAX_PATH and launched with that copy
// as the application name while the command line also names the deep path.
// The copy returns 42 when started with --child, so a matching exit code proves
// the deep executable really ran.
// Built and run by `node tools.js test`.

#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>
#include "PathHelper.h"

#define CHILD_EXIT_CODE 42

static int failures;

static void Expect(BOOL condition, const wchar_t *label)
{
  if (condition) {
    wprintf(L"ok   %ls\n", label);
  }
  else {
    wprintf(L"FAIL %ls\n", label);
    failures++;
  }
}

static void ToExtended(const wchar_t *plain, wchar_t *extended)
{
  wcscpy(extended, L"\\\\?\\");
  wcscat(extended, plain);
}

static void DeleteTestFile(const wchar_t *path)
{
  wchar_t extended[MAX_PATH_LONG];
  ToExtended(path, extended);
  DeleteFileW(extended);
}

// Remove the directory and everything below it, deepest component first.
static void RemoveTree(const wchar_t *plain)
{
  wchar_t extended[MAX_PATH_LONG];
  size_t i;

  ToExtended(plain, extended);
  for (i = wcslen(extended); i > 7; i--) {
    if (extended[i] == L'\\' || extended[i] == L'\0') {
      wchar_t saved = extended[i];
      extended[i] = L'\0';
      RemoveDirectoryW(extended);
      extended[i] = saved;
    }
  }
}

static BOOL CopyFileLong(const wchar_t *src, const wchar_t *dst)
{
  HANDLE hSrc = PathCreateFile(src, GENERIC_READ, FILE_SHARE_READ, NULL,
                               OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
  HANDLE hDst;
  BYTE buf[65536];
  BOOL ok = TRUE;

  if (hSrc == INVALID_HANDLE_VALUE)
    return FALSE;

  hDst = PathCreateFile(dst, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS,
                        FILE_ATTRIBUTE_NORMAL, NULL);
  if (hDst == INVALID_HANDLE_VALUE) {
    CloseHandle(hSrc);
    return FALSE;
  }

  for (;;) {
    DWORD read;
    DWORD written;

    if (!ReadFile(hSrc, buf, sizeof(buf), &read, NULL)) {
      ok = FALSE;
      break;
    }
    if (read == 0)
      break;
    if (!WriteFile(hDst, buf, read, &written, NULL) || written != read) {
      ok = FALSE;
      break;
    }
  }

  CloseHandle(hDst);
  CloseHandle(hSrc);
  return ok;
}

int wmain(int argc, wchar_t *argv[])
{
  wchar_t temp[MAX_PATH_LONG];
  wchar_t deep[MAX_PATH_LONG];
  wchar_t deepApp[MAX_PATH_LONG];
  wchar_t self[MAX_PATH_LONG];
  wchar_t cmd[2 * MAX_PATH_LONG];
  STARTUPINFOW si;
  PROCESS_INFORMATION pi;
  DWORD exitCode = 0;
  BOOL launched;
  int i;

  if (argc > 1 && wcscmp(argv[1], L"--child") == 0)
    return CHILD_EXIT_CODE;

  if (GetTempPathW(MAX_PATH_LONG, temp) == 0) {
    wprintf(L"FAIL temp path\n");
    return 1;
  }

  wcscpy(deep, temp);
  wcscat(deep, L"np2proc");
  for (i = 0; i < 10; i++)
    wcscat(deep, L"\\abcdefghijklmnopqrstuvwxyz012345");
  wprintf(L"deep length = %d\n", (int)wcslen(deep));

  wcscpy(deepApp, deep);
  wcscat(deepApp, L"\\child.exe");

  DeleteTestFile(deepApp);
  RemoveTree(deep);
  if (!PathCreateDirectoryTree(deep)) {
    wprintf(L"FAIL create tree (err %lu)\n", GetLastError());
    return 1;
  }

  if (PathGetModuleFileName(NULL, self, MAX_PATH_LONG) == 0) {
    wprintf(L"FAIL module path\n");
    return 1;
  }

  Expect(PathFileExistsLong(self), L"module path exists");
  Expect(!PathIsDirectoryLong(self), L"module path is not a directory");
  Expect(PathIsDirectoryLong(deep), L"deep directory recognized");
  Expect(!PathIsDirectoryLong(deepApp), L"missing deep file is not a directory");

  Expect(CopyFileLong(self, deepApp), L"copy the executable beyond MAX_PATH");
  Expect(PathFileExistsLong(deepApp), L"copied executable exists");
  Expect(!PathIsDirectoryLong(deepApp), L"deep file is not a directory");

  // The application name is the plain deep path; the helper converts it to
  // the extended form, and the long command line is passed through.
  wcscpy(cmd, L"\"");
  wcscat(cmd, deepApp);
  wcscat(cmd, L"\" --child");

  ZeroMemory(&si, sizeof(si));
  si.cb = sizeof(si);
  ZeroMemory(&pi, sizeof(pi));

  launched = PathCreateProcessLong(deepApp, cmd, NULL, &si, &pi);
  Expect(launched, L"launch the deep executable");
  if (launched) {
    WaitForSingleObject(pi.hProcess, 60000);
    GetExitCodeProcess(pi.hProcess, &exitCode);
    Expect(exitCode == CHILD_EXIT_CODE, L"child ran with the expected exit code");
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
  }

  DeleteTestFile(deepApp);
  RemoveTree(deep);

  if (failures) {
    wprintf(L"%d failure(s)\n", failures);
    return 1;
  }
  wprintf(L"all process checks passed\n");
  return 0;
}
