// uses: PathHelper.c
//
// PathCanonicalizeLong resolves relative segments and separators beyond the
// classic MAX_PATH helper.

#include "unit_test.h"
#include "PathHelper.h"

int wmain(void)
{
  WCHAR buffer[MAX_PATH_LONG];
  WCHAR expected[MAX_PATH_LONG];
  WCHAR current[MAX_PATH_LONG];

  wcscpy_s(buffer,_countof(buffer),L"C:\\alpha\\.\\beta\\..\\gamma");
  Check(PathCanonicalizeLong(buffer,_countof(buffer)),
        L"canonicalize mixed segments succeeds");
  Check(wcscmp(buffer,L"C:\\alpha\\gamma") == 0,
        L"dot and dot-dot segments are resolved");

  wcscpy_s(buffer,_countof(buffer),L"C:/alpha//beta");
  Check(PathCanonicalizeLong(buffer,_countof(buffer)),
        L"canonicalize forward slashes succeeds");
  Check(wcscmp(buffer,L"C:\\alpha\\beta") == 0,
        L"forward slashes and duplicate separators are normalized");

  wcscpy_s(buffer,_countof(buffer),L"C:\\alpha\\gamma");
  Check(PathCanonicalizeLong(buffer,_countof(buffer)) &&
        wcscmp(buffer,L"C:\\alpha\\gamma") == 0,
        L"already canonical path is preserved");

  GetCurrentDirectoryW(_countof(current),current);
  wcscpy_s(buffer,_countof(buffer),L"relative\\child");
  Check(PathCanonicalizeLong(buffer,_countof(buffer)),
        L"relative path is made absolute");
  swprintf_s(expected,_countof(expected),L"%ls\\relative\\child",current);
  Check(wcscmp(buffer,expected) == 0,
        L"relative path resolves against the current directory");

  wcscpy_s(buffer,_countof(buffer),L"C:\\alpha\\beta\\gamma");
  Check(PathCanonicalizeLong(buffer,12),
        L"small buffer still reports success with truncation");
  Check(buffer[11] == L'\0' && wcslen(buffer) == 11,
        L"truncated canonical path is terminated");

  Check(!PathCanonicalizeLong(NULL,MAX_PATH_LONG),
        L"null path fails");
  Check(!PathCanonicalizeLong(buffer,0),
        L"zero capacity fails");

  return UnitFinish();
}
