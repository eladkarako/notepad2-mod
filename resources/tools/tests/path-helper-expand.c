// uses: PathHelper.c
//
// PathExpandEnvironmentStrings resolves variables through a heap buffer and
// leaves unknown names intact.

#include "unit_test.h"
#include "PathHelper.h"

int wmain(void)
{
  WCHAR buffer[MAX_PATH_LONG];
  WCHAR expected[MAX_PATH_LONG];
  WCHAR windows[MAX_PATH_LONG];

  SetEnvironmentVariableW(L"NP2_EXPAND_TEST",L"expanded-value");

  wcscpy_s(buffer,_countof(buffer),L"%NP2_EXPAND_TEST%\\file.txt");
  PathExpandEnvironmentStrings(buffer,_countof(buffer));
  Check(wcscmp(buffer,L"expanded-value\\file.txt") == 0,
        L"custom variable is expanded");

  wcscpy_s(buffer,_countof(buffer),L"%SystemRoot%\\system32");
  PathExpandEnvironmentStrings(buffer,_countof(buffer));
  GetWindowsDirectoryW(windows,_countof(windows));
  swprintf_s(expected,_countof(expected),L"%ls\\system32",windows);
  Check(wcscmp(buffer,expected) == 0,
        L"SystemRoot is expanded");

  wcscpy_s(buffer,_countof(buffer),L"%NP2_MISSING_VARIABLE%\\x");
  PathExpandEnvironmentStrings(buffer,_countof(buffer));
  Check(wcscmp(buffer,L"%NP2_MISSING_VARIABLE%\\x") == 0,
        L"unknown variable is left untouched");

  wcscpy_s(buffer,_countof(buffer),L"before-%NP2_EXPAND_TEST%-after");
  PathExpandEnvironmentStrings(buffer,_countof(buffer));
  Check(wcscmp(buffer,L"before-expanded-value-after") == 0,
        L"variable inside surrounding text is expanded");

  wcscpy_s(buffer,_countof(buffer),L"plain text");
  PathExpandEnvironmentStrings(buffer,_countof(buffer));
  Check(wcscmp(buffer,L"plain text") == 0,
        L"text without variables is unchanged");

  wcscpy_s(buffer,_countof(buffer),L"%NP2_EXPAND_TEST%\\tail");
  PathExpandEnvironmentStrings(buffer,6);
  Check(wcscmp(buffer,L"expan") == 0,
        L"result is truncated to the source buffer size");

  PathExpandEnvironmentStrings(NULL,0);
  Check(TRUE,L"null buffer is ignored");

  SetEnvironmentVariableW(L"NP2_EXPAND_TEST",NULL);
  return UnitFinish();
}
