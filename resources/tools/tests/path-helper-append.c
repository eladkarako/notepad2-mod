// uses: PathHelper.c
//
// PathAppendLong joins path components without adding duplicate separators
// and truncates safely when the caller buffer is too small.

#include "unit_test.h"
#include "PathHelper.h"

int wmain(void)
{
  WCHAR buffer[64];
  WCHAR tiny[12];

  wcscpy_s(buffer,_countof(buffer),L"");
  Check(PathAppendLong(buffer,_countof(buffer),L"file.txt"),
        L"append to empty path succeeds");
  Check(wcscmp(buffer,L"file.txt") == 0,
        L"append to empty path adds no separator");

  wcscpy_s(buffer,_countof(buffer),L"C:\\dir");
  Check(PathAppendLong(buffer,_countof(buffer),L"\\sub") &&
        wcscmp(buffer,L"C:\\dir\\sub") == 0,
        L"leading separator in component is not duplicated");

  wcscpy_s(buffer,_countof(buffer),L"C:\\dir/");
  Check(PathAppendLong(buffer,_countof(buffer),L"file") &&
        wcscmp(buffer,L"C:\\dir/file") == 0,
        L"trailing forward slash is a separator");

  wcscpy_s(buffer,_countof(buffer),L"C:\\dir");
  Check(PathAppendLong(buffer,_countof(buffer),L"") &&
        wcscmp(buffer,L"C:\\dir") == 0,
        L"empty component leaves the path unchanged");

  wcscpy_s(tiny,_countof(tiny),L"C:\\dir");
  Check(!PathAppendLong(tiny,_countof(tiny),L"too-long-file-name"),
        L"too small buffer fails");
  Check(wcslen(tiny) < _countof(tiny) &&
        wcscmp(tiny,L"C:\\dir\\too-") == 0,
        L"truncated append is terminated");

  wcscpy_s(tiny,_countof(tiny),L"C:\\1234567");
  Check(!PathAppendLong(tiny,_countof(tiny),L"abcdef"),
        L"append that only fits part of a component fails");
  Check(tiny[_countof(tiny) - 1] == L'\0',
        L"partial append keeps a terminator");

  Check(!PathAppendLong(NULL,_countof(buffer),L"x"),
        L"null destination fails");
  Check(!PathAppendLong(buffer,_countof(buffer),NULL),
        L"null component fails");
  Check(!PathAppendLong(buffer,0,L"x"),
        L"zero capacity fails");

  return UnitFinish();
}
