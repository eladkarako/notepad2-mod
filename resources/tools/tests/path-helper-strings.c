// uses: PathHelper.c
//
// Unit tests for the pure string/path helpers in src/PathHelper.c.
// Built and run by `node tools.js test` (see resources/tools/lib/test.js).
// Each "uses:" line above names a source file under src/ to link in.

#include <windows.h>
#include <stdio.h>
#include <wchar.h>
#include "PathHelper.h"

static int failures = 0;

static void expect(const wchar_t *what, const wchar_t *got, const wchar_t *want)
{
  if (wcscmp(got, want) != 0) {
    wprintf(L"FAIL %ls: got [%ls] want [%ls]\n", what, got, want);
    failures++;
  } else {
    wprintf(L"ok   %ls -> [%ls]\n", what, got);
  }
}

static void check(const wchar_t *what, BOOL ok)
{
  if (ok) {
    wprintf(L"ok   %ls\n", what);
  } else {
    wprintf(L"FAIL %ls\n", what);
    failures++;
  }
}

int wmain(void)
{
  wchar_t buf[MAX_PATH_LONG];
  wchar_t ext[MAX_PATH_LONG];

  wcscpy(buf, L"C:\\a");
  PathAppendLong(buf, MAX_PATH_LONG, L"b.txt");
  expect(L"append to dir", buf, L"C:\\a\\b.txt");

  wcscpy(buf, L"C:\\a\\");
  PathAppendLong(buf, MAX_PATH_LONG, L"b.txt");
  expect(L"append with trailing sep", buf, L"C:\\a\\b.txt");

  wcscpy(buf, L"C:\\a\\b\\notepad2.ini");
  PathRemoveFileSpecLong(buf, MAX_PATH_LONG);
  expect(L"remove file spec", buf, L"C:\\a\\b");

  wcscpy(buf, L"C:\\a\\notepad2.exe");
  PathRenameExtensionLong(buf, MAX_PATH_LONG, L".ini");
  expect(L"rename extension", buf, L"C:\\a\\notepad2.ini");

  wcscpy(buf, L"C:\\a\\notepad2");
  PathRenameExtensionLong(buf, MAX_PATH_LONG, L".ini");
  expect(L"add extension", buf, L"C:\\a\\notepad2.ini");

  wcscpy(buf, L"C:\\x\\y");
  PathToExtendedPath(buf, ext, MAX_PATH_LONG);
  expect(L"to extended drive", ext, L"\\\\?\\C:\\x\\y");

  wcscpy(buf, L"\\\\server\\share\\x");
  PathToExtendedPath(buf, ext, MAX_PATH_LONG);
  expect(L"to extended UNC", ext, L"\\\\?\\UNC\\server\\share\\x");

  wcscpy(ext, L"\\\\?\\C:\\x\\y");
  PathFromExtendedPath(ext);
  expect(L"from extended drive", ext, L"C:\\x\\y");

  wcscpy(ext, L"\\\\?\\UNC\\server\\share\\x");
  PathFromExtendedPath(ext);
  expect(L"from extended UNC", ext, L"\\\\server\\share\\x");

  wcscpy(buf, L"C:\\a\\..\\b");
  PathCanonicalizeLong(buf, MAX_PATH_LONG);
  expect(L"canonicalize", buf, L"C:\\b");

  wcscpy(buf, L"%SystemRoot%\\x");
  PathExpandEnvironmentStrings(buf, MAX_PATH_LONG);
  {
    wchar_t want[MAX_PATH_LONG];
    GetWindowsDirectoryW(want, MAX_PATH_LONG);
    wcscat(want, L"\\x");
    expect(L"expand env", buf, want);
  }

  // Quoting must keep working beyond MAX_PATH, where PathQuoteSpaces does not.
  {
    wchar_t original[MAX_PATH_LONG];
    wchar_t want[MAX_PATH_LONG + 2];

    wcscpy(buf, L"D:\\");
    while (wcslen(buf) < 300)
      wcscat(buf, L"abcdefghij\\");
    wcscat(buf, L"a b.txt");
    wcscpy(original, buf);

    wcscpy(want, L"\"");
    wcscat(want, original);
    wcscat(want, L"\"");
    check(L"quote long path", PathQuoteSpacesLong(buf, MAX_PATH_LONG));
    expect(L"quoted long path", buf, want);
    check(L"unquote long path", PathUnquoteSpacesLong(buf));
    expect(L"unquoted long path", buf, original);
  }

  wcscpy(buf, L"C:\\a b.txt");
  PathQuoteSpacesLong(buf, MAX_PATH_LONG);
  expect(L"quote short path", buf, L"\"C:\\a b.txt\"");

  wcscpy(buf, L"C:\\a.txt");
  PathQuoteSpacesLong(buf, MAX_PATH_LONG);
  expect(L"path without space unchanged", buf, L"C:\\a.txt");

  wcscpy(buf, L"\"C:\\a.txt\"");
  PathQuoteSpacesLong(buf, MAX_PATH_LONG);
  expect(L"already quoted unchanged", buf, L"\"C:\\a.txt\"");

  wcscpy(buf, L"C:\\a.txt");
  check(L"unquote unquoted fails", !PathUnquoteSpacesLong(buf));
  expect(L"unquote unquoted unchanged", buf, L"C:\\a.txt");

  wcscpy(buf, L"\"\"");
  check(L"unquote empty quoted", PathUnquoteSpacesLong(buf));
  expect(L"unquoted empty", buf, L"");

  wcscpy(buf, L"C:\\a b");
  check(L"quote with no room fails", !PathQuoteSpacesLong(buf, 7));
  expect(L"failed quote unchanged", buf, L"C:\\a b");

  if (failures) {
    wprintf(L"%d failure(s)\n", failures);
    return 1;
  }
  wprintf(L"all string path checks passed\n");
  return 0;
}
