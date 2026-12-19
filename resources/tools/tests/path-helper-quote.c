// uses: PathHelper.c
//
// PathQuoteSpacesLong and PathUnquoteSpacesLong quote paths with spaces,
// preserve other paths and report overflow without corrupting the buffer.

#include "unit_test.h"
#include "PathHelper.h"

int wmain(void)
{
  WCHAR buffer[MAX_PATH_LONG];
  WCHAR tiny[8];
  WCHAR original[MAX_PATH_LONG];

  wcscpy_s(buffer,_countof(buffer),L"");
  Check(PathQuoteSpacesLong(buffer,_countof(buffer)) &&
        wcscmp(buffer,L"") == 0,
        L"empty path is unchanged");

  wcscpy_s(buffer,_countof(buffer),L"C:\\plain.txt");
  Check(PathQuoteSpacesLong(buffer,_countof(buffer)) &&
        wcscmp(buffer,L"C:\\plain.txt") == 0,
        L"path without spaces is unchanged");

  wcscpy_s(buffer,_countof(buffer),L"C:\\tab\tname.txt");
  Check(PathQuoteSpacesLong(buffer,_countof(buffer)) &&
        wcscmp(buffer,L"C:\\tab\tname.txt") == 0,
        L"tab does not trigger quoting");

  wcscpy_s(buffer,_countof(buffer),L"a b");
  Check(!PathQuoteSpacesLong(buffer,5) &&
        wcscmp(buffer,L"a b") == 0,
        L"one short of the required capacity fails unchanged");
  Check(PathQuoteSpacesLong(buffer,6) &&
        wcscmp(buffer,L"\"a b\"") == 0,
        L"exact capacity quotes successfully");

  wcscpy_s(buffer,_countof(buffer),L"\"unbalanced");
  Check(PathQuoteSpacesLong(buffer,_countof(buffer)) &&
        wcscmp(buffer,L"\"unbalanced") == 0,
        L"already starting with a quote is left unchanged");

  wcscpy_s(buffer,_countof(buffer),L"\"a\"");
  Check(PathUnquoteSpacesLong(buffer) && wcscmp(buffer,L"a") == 0,
        L"one pair of quotes is removed");

  wcscpy_s(buffer,_countof(buffer),L"\"a\"b\"");
  Check(PathUnquoteSpacesLong(buffer) && wcscmp(buffer,L"a\"b") == 0,
        L"only the outer quote pair is removed");

  wcscpy_s(buffer,_countof(buffer),L"\"");
  Check(!PathUnquoteSpacesLong(buffer) &&
        wcscmp(buffer,L"\"") == 0,
        L"single quote is not a pair");

  wcscpy_s(buffer,_countof(buffer),L"\"unmatched");
  Check(!PathUnquoteSpacesLong(buffer) &&
        wcscmp(buffer,L"\"unmatched") == 0,
        L"unmatched quote is unchanged");

  wcscpy_s(buffer,_countof(buffer),L"D:\\");
  while (wcslen(buffer) < 300)
    wcscat_s(buffer,_countof(buffer),L"abcdefghij\\");
  wcscat_s(buffer,_countof(buffer),L"a b.txt");
  wcscpy_s(original,_countof(original),buffer);
  Check(PathQuoteSpacesLong(buffer,_countof(buffer)),
        L"long path with spaces is quoted");
  Check(buffer[0] == L'"' && buffer[wcslen(buffer) - 1] == L'"',
        L"long quoted path has both quotes");
  Check(PathUnquoteSpacesLong(buffer) && wcscmp(buffer,original) == 0,
        L"long quoted path round-trips");

  Check(!PathQuoteSpacesLong(NULL,10),L"null quote path fails");
  Check(!PathUnquoteSpacesLong(NULL),L"null unquote path fails");
  Check(!PathQuoteSpacesLong(tiny,0),L"zero capacity fails");

  return UnitFinish();
}
