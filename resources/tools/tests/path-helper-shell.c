// uses: PathHelper.c
//
// Tests PathShellExecuteEx. The shell rejects files at or beyond MAX_PATH, but
// a copy of this program placed in a deep directory is still started through
// the CreateProcess fallback when launched with --child. A short path goes
// through ShellExecuteEx itself. Built and run by `node tools.js test`.

#include <windows.h>
#include <shellapi.h>
#include <stdio.h>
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

// Launch lpFile through PathShellExecuteEx and return its exit code, or
// 0xFFFFFFFF when it could not be started or finished.
static DWORD LaunchAndWait(const wchar_t *file, const wchar_t *params)
{
  SHELLEXECUTEINFOW sei;
  DWORD exitCode = 0xFFFFFFFF;

  ZeroMemory(&sei, sizeof(sei));
  sei.cbSize = sizeof(sei);
  sei.fMask = SEE_MASK_NOCLOSEPROCESS | SEE_MASK_FLAG_NO_UI;
  sei.lpVerb = L"open";
  sei.lpFile = file;
  sei.lpParameters = params;
  sei.nShow = SW_SHOWNORMAL;

  if (!PathShellExecuteEx(&sei))
    return 0xFFFFFFFF;

  if (sei.hProcess == NULL)
    return 0xFFFFFFFF;

  WaitForSingleObject(sei.hProcess, 60000);
  GetExitCodeProcess(sei.hProcess, &exitCode);
  CloseHandle(sei.hProcess);
  return exitCode;
}

int wmain(int argc, wchar_t *argv[])
{
  wchar_t temp[MAX_PATH_LONG];
  wchar_t deep[MAX_PATH_LONG];
  wchar_t deepApp[MAX_PATH_LONG];
  wchar_t self[MAX_PATH_LONG];
  int i;

  if (argc > 1 && wcscmp(argv[1], L"--child") == 0)
    return CHILD_EXIT_CODE;

  if (GetTempPathW(MAX_PATH_LONG, temp) == 0) {
    wprintf(L"FAIL temp path\n");
    return 1;
  }

  wcscpy(deep, temp);
  wcscat(deep, L"np2shell");
  for (i = 0; i < 10; i++)
    wcscat(deep, L"\\abcdefghijklmnopqrstuvwxyz012345");
  wcscpy(deepApp, deep);
  wcscat(deepApp, L"\\child.exe");
  wprintf(L"deep length = %d\n", (int)wcslen(deep));

  if (PathGetModuleFileName(NULL, self, MAX_PATH_LONG) == 0) {
    wprintf(L"FAIL module path\n");
    return 1;
  }

  if (!PathCreateDirectoryTree(deep)) {
    wprintf(L"FAIL create tree (err %lu)\n", GetLastError());
    return 1;
  }
  if (!CopyFileLong(self, deepApp)) {
    wprintf(L"FAIL copy the executable (err %lu)\n", GetLastError());
    return 1;
  }

  // The short form of the test program goes through ShellExecuteEx itself.
  Expect(LaunchAndWait(self, L"--child") == CHILD_EXIT_CODE,
         L"short executable launched through the shell");
  Expect(LaunchAndWait(deepApp, L"--child") == CHILD_EXIT_CODE,
         L"deep executable launched through the fallback");

  {
    wchar_t extended[MAX_PATH_LONG];
    size_t n;

    PathToExtendedPath(deepApp, extended, MAX_PATH_LONG);
    DeleteFileW(extended);

    PathToExtendedPath(deep, extended, MAX_PATH_LONG);
    for (n = wcslen(extended); n > 7; n--) {
      if (extended[n] == L'\\' || extended[n] == L'\0') {
        wchar_t saved = extended[n];
        extended[n] = L'\0';
        RemoveDirectoryW(extended);
        extended[n] = saved;
      }
    }
  }

  if (failures) {
    wprintf(L"%d failure(s)\n", failures);
    return 1;
  }
  wprintf(L"all shell checks passed\n");
  return 0;
}
