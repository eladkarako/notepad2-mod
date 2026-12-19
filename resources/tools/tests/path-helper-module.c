// uses: PathHelper.c
//
// PathGetModuleFileName returns the full test executable path, supports a
// large buffer and truncates safely when the caller buffer is tiny.

#include "unit_test.h"
#include "PathHelper.h"

int wmain(void)
{
  WCHAR buffer[MAX_PATH_LONG];
  WCHAR reference[MAX_PATH_LONG];
  WCHAR tiny[8];
  DWORD length;
  DWORD referenceLength;

  referenceLength = GetModuleFileNameW(NULL,reference,_countof(reference));
  Check(referenceLength > 0 && referenceLength < _countof(reference),
        L"reference module name fits");
  Check(wcsstr(reference,L"path-helper-module.exe") != NULL,
        L"reference path names the test executable");

  length = PathGetModuleFileName(NULL,buffer,_countof(buffer));
  Check(length == referenceLength &&
        lstrcmpiW(buffer,reference) == 0,
        L"large buffer returns the full module path");

  length = PathGetModuleFileName(NULL,tiny,_countof(tiny));
  Check(length == _countof(tiny) - 1,
        L"tiny buffer reports the truncated length");
  Check(tiny[_countof(tiny) - 1] == L'\0',
        L"tiny buffer is always terminated");
  Check(wcslen(tiny) == _countof(tiny) - 1,
        L"tiny buffer holds the prefix");

  Check(PathGetModuleFileName(NULL,NULL,_countof(buffer)) == 0,
        L"null buffer returns zero");
  Check(PathGetModuleFileName(NULL,buffer,0) == 0,
        L"zero capacity returns zero");

  return UnitFinish();
}
