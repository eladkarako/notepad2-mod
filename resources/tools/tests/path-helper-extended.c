// uses: PathHelper.c
//
// PathToExtendedPath and PathFromExtendedPath handle drive, UNC, relative and
// already-extended paths, including truncation.

#include "unit_test.h"
#include "PathHelper.h"

int wmain(void)
{
  WCHAR buffer[MAX_PATH_LONG];
  WCHAR ext[MAX_PATH_LONG];

  wcscpy_s(buffer,_countof(buffer),L"C:\\alpha\\beta");
  Check(PathToExtendedPath(buffer,ext,_countof(ext)),
        L"drive path converts");
  Check(wcscmp(ext,L"\\\\?\\C:\\alpha\\beta") == 0,
        L"drive path gets the extended prefix");

  wcscpy_s(buffer,_countof(buffer),L"\\\\server\\share\\dir");
  Check(PathToExtendedPath(buffer,ext,_countof(ext)),
        L"UNC path converts");
  Check(wcscmp(ext,L"\\\\?\\UNC\\server\\share\\dir") == 0,
        L"UNC path gets the UNC prefix");

  wcscpy_s(buffer,_countof(buffer),L"relative\\path");
  Check(PathToExtendedPath(buffer,ext,_countof(ext)),
        L"relative path copies");
  Check(wcscmp(ext,L"relative\\path") == 0,
        L"relative path is not extended");

  wcscpy_s(buffer,_countof(buffer),L"\\rooted\\path");
  Check(PathToExtendedPath(buffer,ext,_countof(ext)),
        L"rooted path copies");
  Check(wcscmp(ext,L"\\rooted\\path") == 0,
        L"rooted path is not extended");

  wcscpy_s(buffer,_countof(buffer),L"\\\\?\\C:\\already");
  Check(PathToExtendedPath(buffer,ext,_countof(ext)),
        L"already extended path copies");
  Check(wcscmp(ext,L"\\\\?\\C:\\already") == 0,
        L"already extended path is unchanged");

  wcscpy_s(buffer,_countof(buffer),L"C:\\alpha\\beta");
  Check(!PathToExtendedPath(buffer,ext,6),
        L"too small buffer fails");
  Check(wcscmp(ext,L"\\\\?\\C") == 0 && ext[5] == L'\0',
        L"failed conversion is truncated safely");

  Check(!PathToExtendedPath(NULL,ext,_countof(ext)),
        L"null source fails");
  Check(!PathToExtendedPath(buffer,NULL,_countof(ext)),
        L"null destination fails");
  Check(!PathToExtendedPath(buffer,ext,0),
        L"zero capacity fails");

  wcscpy_s(ext,_countof(ext),L"\\\\?\\C:\\alpha\\beta");
  PathFromExtendedPath(ext);
  Check(wcscmp(ext,L"C:\\alpha\\beta") == 0,
        L"extended drive prefix is stripped");

  wcscpy_s(ext,_countof(ext),L"\\\\?\\UNC\\server\\share\\dir");
  PathFromExtendedPath(ext);
  Check(wcscmp(ext,L"\\\\server\\share\\dir") == 0,
        L"extended UNC prefix is stripped");

  wcscpy_s(ext,_countof(ext),L"C:\\plain\\path");
  PathFromExtendedPath(ext);
  Check(wcscmp(ext,L"C:\\plain\\path") == 0,
        L"plain path is unchanged by strip");

  PathFromExtendedPath(NULL);
  Check(TRUE,L"null strip is ignored");

  return UnitFinish();
}
