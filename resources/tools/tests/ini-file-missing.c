// uses: IniFile.c, PathHelper.c
//
// IniFile reads treat a missing file as empty, write operations create it,
// and a path that is a directory is reported as unusable.

#include "unit_test.h"
#include "IniFile.h"
#include "PathHelper.h"

int wmain(void)
{
  WCHAR root[MAX_PATH_LONG];
  WCHAR file[MAX_PATH_LONG];
  WCHAR value[64];
  WCHAR section[128];

  if (!UnitCreateTempDir(root,_countof(root),L"inimissing"))
    return 1;
  swprintf_s(file,_countof(file),L"%ls\\settings.ini",root);

  Check(IniFile_GetSection(file,L"Sec",section,_countof(section)) == 0 &&
        section[0] == L'\0',
        L"missing file section is empty");
  Check(IniFile_GetInt(file,L"Sec",L"Key",5) == 5,
        L"missing file integer is the default");
  Check(!UnitFileExists(file),L"reads do not create the file");

  Check(IniFile_SetSection(file,L"NewSec",L"A=1\0B=2\0"),
        L"set section creates a missing file");
  Check(UnitFileExists(file),L"file now exists");
  IniFile_GetString(file,L"NewSec",L"B",L"",value,_countof(value));
  Check(wcscmp(value,L"2") == 0,L"created file is readable");

  IniFile_GetString(root,L"Sec",L"Key",L"fallback",value,_countof(value));
  Check(wcscmp(value,L"fallback") == 0,
        L"directory path reads as missing and returns the default");
  Check(!IniFile_SetString(root,L"Sec",L"Key",L"v"),
        L"writing to a directory path fails");

  Check(IniFile_GetString(file,L"NewSec",L"A",L"",value,2) == 1 &&
        wcscmp(value,L"1") == 0,
        L"two-character buffer holds one character plus terminator");

  UnitRemoveTree(root);
  return UnitFinish();
}
