// uses: PathHelper.c
//
// Long-path file-system tests for src/PathHelper.c: creates a directory tree
// well beyond MAX_PATH, then exercises the file API wrappers on a file inside
// it. Built and run by `node tools.js test`.

#include <windows.h>
#include <stdio.h>
#include <wchar.h>
#include "PathHelper.h"

int wmain(void)
{
  wchar_t base[MAX_PATH_LONG];
  wchar_t deep[MAX_PATH_LONG];
  wchar_t file[MAX_PATH_LONG];
  wchar_t ext[MAX_PATH_LONG];
  HANDLE h;
  DWORD written = 0;
  DWORD attrs;
  WIN32_FIND_DATAW fd;
  int i;
  int failures = 0;

  GetTempPathW(MAX_PATH_LONG, base);
  wcscat(base, L"np2long");
  wcscpy(deep, base);
  for (i = 0; i < 10; i++)
    wcscat(deep, L"\\abcdefghijklmnopqrstuvwxyz012345");

  wprintf(L"deep length = %d\n", (int)wcslen(deep));

  if (!PathCreateDirectoryTree(deep)) {
    wprintf(L"FAIL create tree (err %lu)\n", GetLastError());
    return 1;
  }
  wprintf(L"ok   create tree\n");

  wcscpy(file, deep);
  wcscat(file, L"\\test.txt");

  h = PathCreateFile(file, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
  if (h == INVALID_HANDLE_VALUE) {
    wprintf(L"FAIL create file (err %lu, len %d)\n", GetLastError(), (int)wcslen(file));
    return 1;
  }
  WriteFile(h, "hello", 5, &written, NULL);
  CloseHandle(h);
  wprintf(L"ok   create/write %lu bytes\n", written);

  attrs = PathGetFileAttributes(file);
  wprintf(L"%ls get attributes (0x%lx)\n", attrs == INVALID_FILE_ATTRIBUTES ? L"FAIL" : L"ok  ", attrs);

  wprintf(L"%ls exists\n", PathFileExistsLong(file) ? L"ok  " : L"FAIL");

  h = PathFindFirstFile(file, &fd);
  if (h == INVALID_HANDLE_VALUE) { wprintf(L"FAIL find first\n"); failures++; }
  else { wprintf(L"ok   find first -> %ls\n", fd.cFileName); FindClose(h); }

  if (!PathSetFileAttributes(file, FILE_ATTRIBUTE_NORMAL)) { wprintf(L"FAIL set attributes\n"); failures++; }

  PathToExtendedPath(file, ext, MAX_PATH_LONG);
  wprintf(L"ok   extended -> %ls\n", ext);
  if (!DeleteFileW(ext)) { wprintf(L"FAIL delete (err %lu)\n", GetLastError()); failures++; }
  else wprintf(L"ok   delete\n");

  if (attrs == INVALID_FILE_ATTRIBUTES) failures++;
  if (failures) { wprintf(L"%d failure(s)\n", failures); return 1; }
  wprintf(L"all long-path file checks passed\n");
  return 0;
}
