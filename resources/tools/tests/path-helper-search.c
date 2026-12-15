// uses: PathHelper.c
//
// Tests for PathSearchFileLong in src/PathHelper.c: a fully qualified name is
// only checked, a relative one is looked up next to the executable, in the
// current directory and on PATH, without the MAX_PATH limit of SearchPath.
// Built and run by `node tools.js test`.

#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <wchar.h>
#include "PathHelper.h"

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

static BOOL CreateTestFile(const wchar_t *path)
{
  HANDLE h = PathCreateFile(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS,
                            FILE_ATTRIBUTE_NORMAL, NULL);
  if (h == INVALID_HANDLE_VALUE)
    return FALSE;
  CloseHandle(h);
  return TRUE;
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

int wmain(void)
{
  wchar_t temp[MAX_PATH_LONG];
  wchar_t deep[MAX_PATH_LONG];
  wchar_t deepFile[MAX_PATH_LONG];
  wchar_t deepOrdered[MAX_PATH_LONG];
  wchar_t cwdDir[MAX_PATH_LONG];
  wchar_t cwdFile[MAX_PATH_LONG];
  wchar_t cwdOrdered[MAX_PATH_LONG];
  wchar_t appDir[MAX_PATH_LONG];
  wchar_t appFile[MAX_PATH_LONG];
  wchar_t found[MAX_PATH_LONG];
  wchar_t oldPath[32767];
  wchar_t oldCwd[MAX_PATH_LONG];
  wchar_t missing[MAX_PATH_LONG];
  int i;

  if (GetTempPathW(MAX_PATH_LONG, temp) == 0) {
    wprintf(L"FAIL temp path\n");
    return 1;
  }

  wcscpy(deep, temp);
  wcscat(deep, L"np2search");
  for (i = 0; i < 10; i++)
    wcscat(deep, L"\\abcdefghijklmnopqrstuvwxyz012345");
  wprintf(L"deep length = %d\n", (int)wcslen(deep));

  if (!PathCreateDirectoryTree(deep)) {
    wprintf(L"FAIL create tree (err %lu)\n", GetLastError());
    return 1;
  }

  wcscpy(deepFile, deep);
  wcscat(deepFile, L"\\needle.txt");
  wcscpy(deepOrdered, deep);
  wcscat(deepOrdered, L"\\order.txt");
  if (!CreateTestFile(deepFile) || !CreateTestFile(deepOrdered)) {
    wprintf(L"FAIL create deep files (err %lu)\n", GetLastError());
    return 1;
  }

  // A fully qualified name is returned when it exists and rejected otherwise.
  Expect(PathSearchFileLong(deepFile, found, MAX_PATH_LONG) &&
         _wcsicmp(found, deepFile) == 0,
         L"absolute path beyond MAX_PATH");
  wcscpy(missing, temp);
  wcscat(missing, L"np2search-missing\\no-such-file.txt");
  Expect(!PathSearchFileLong(missing, found, MAX_PATH_LONG),
         L"missing absolute path is not invented");

  // The executable's directory comes first.
  if (PathGetModuleFileName(NULL, appDir, MAX_PATH_LONG) == 0 ||
      !PathRemoveFileSpecLong(appDir, MAX_PATH_LONG)) {
    wprintf(L"FAIL module path\n");
    return 1;
  }
  wcscpy(appFile, appDir);
  wcscat(appFile, L"\\np2-search-probe.txt");
  if (CreateTestFile(appFile)) {
    Expect(PathSearchFileLong(L"np2-search-probe.txt", found, MAX_PATH_LONG) &&
           _wcsicmp(found, appFile) == 0,
           L"relative name found next to the executable");
    DeleteTestFile(appFile);
  }
  else {
    wprintf(L"FAIL create probe next to the executable (err %lu)\n", GetLastError());
    failures++;
  }

  // Save the process state before changing it.
  if (GetCurrentDirectoryW(MAX_PATH_LONG, oldCwd) == 0 ||
      GetEnvironmentVariableW(L"PATH", oldPath, 32767) == 0) {
    wprintf(L"FAIL save environment (err %lu)\n", GetLastError());
    return 1;
  }

  wcscpy(cwdDir, temp);
  wcscat(cwdDir, L"np2searchcwd");
  if (!PathCreateDirectoryTree(cwdDir)) {
    wprintf(L"FAIL create cwd tree (err %lu)\n", GetLastError());
    return 1;
  }
  wcscpy(cwdFile, cwdDir);
  wcscat(cwdFile, L"\\cwdneedle.txt");
  wcscpy(cwdOrdered, cwdDir);
  wcscat(cwdOrdered, L"\\order.txt");
  if (!CreateTestFile(cwdFile) || !CreateTestFile(cwdOrdered)) {
    wprintf(L"FAIL create cwd files (err %lu)\n", GetLastError());
    return 1;
  }

  if (!SetCurrentDirectoryW(cwdDir)) {
    wprintf(L"FAIL set current directory (err %lu)\n", GetLastError());
    return 1;
  }
  Expect(PathSearchFileLong(L"cwdneedle.txt", found, MAX_PATH_LONG) &&
         _wcsicmp(found, cwdFile) == 0,
         L"relative name found in the current directory");

  // PATH is the last place searched, and it may hold a path beyond MAX_PATH.
  if (!SetEnvironmentVariableW(L"PATH", deep)) {
    wprintf(L"FAIL set PATH (err %lu)\n", GetLastError());
    return 1;
  }
  Expect(PathSearchFileLong(L"needle.txt", found, MAX_PATH_LONG) &&
         _wcsicmp(found, deepFile) == 0,
         L"relative name found on PATH beyond MAX_PATH");
  Expect(PathSearchFileLong(L"order.txt", found, MAX_PATH_LONG) &&
         _wcsicmp(found, cwdOrdered) == 0,
         L"current directory wins over PATH");

  SetEnvironmentVariableW(L"PATH", oldPath);
  SetCurrentDirectoryW(oldCwd);

  DeleteTestFile(cwdFile);
  DeleteTestFile(cwdOrdered);
  DeleteTestFile(deepFile);
  DeleteTestFile(deepOrdered);
  RemoveTree(cwdDir);
  RemoveTree(deep);

  if (failures) {
    wprintf(L"%d failure(s)\n", failures);
    return 1;
  }
  wprintf(L"all long-path search checks passed\n");
  return 0;
}
