// uses: PathHelper.c
//
// PathRemoveFileSpecLong removes the last component after trailing separators
// and supports forward slashes and long paths.

#include "unit_test.h"
#include "PathHelper.h"

int wmain(void)
{
  WCHAR buffer[MAX_PATH_LONG];

  wcscpy_s(buffer,_countof(buffer),L"C:\\alpha\\beta\\");
  Check(PathRemoveFileSpecLong(buffer,_countof(buffer)) &&
        wcscmp(buffer,L"C:\\alpha") == 0,
        L"trailing separator does not become the file name");

  wcscpy_s(buffer,_countof(buffer),L"C:\\alpha/beta");
  Check(PathRemoveFileSpecLong(buffer,_countof(buffer)) &&
        wcscmp(buffer,L"C:\\alpha") == 0,
        L"forward slash is recognized as a separator");

  wcscpy_s(buffer,_countof(buffer),L"C:\\alpha\\beta/gamma");
  Check(PathRemoveFileSpecLong(buffer,_countof(buffer)) &&
        wcscmp(buffer,L"C:\\alpha\\beta") == 0,
        L"mixed separators are removed with the file spec");

  wcscpy_s(buffer,_countof(buffer),L"file.txt");
  Check(PathRemoveFileSpecLong(buffer,_countof(buffer)) &&
        buffer[0] == L'\0',
        L"single component becomes empty");

  wcscpy_s(buffer,_countof(buffer),L"");
  Check(!PathRemoveFileSpecLong(buffer,_countof(buffer)),
        L"empty path returns FALSE");

  UnitBuildDeepPath(L"C:\\deep",buffer,_countof(buffer),10);
  wcscat_s(buffer,_countof(buffer),L"\\leaf.txt");
  Check(wcslen(buffer) > MAX_PATH,
        L"test path exceeds MAX_PATH");
  Check(PathRemoveFileSpecLong(buffer,_countof(buffer)),
        L"remove file spec works beyond MAX_PATH");
  Check(wcslen(buffer) > MAX_PATH && wcsstr(buffer,L"\\leaf.txt") == NULL,
        L"deep leaf component is removed");

  Check(!PathRemoveFileSpecLong(NULL,MAX_PATH_LONG),
        L"null path fails");
  Check(!PathRemoveFileSpecLong(buffer,0),
        L"zero capacity fails");

  return UnitFinish();
}
