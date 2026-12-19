// uses: IniFile.c, PathHelper.c
//
// IniFile default values, integer parsing and buffer limits.

#include "unit_test.h"
#include "IniFile.h"
#include "PathHelper.h"

int wmain(void)
{
  WCHAR root[MAX_PATH_LONG];
  WCHAR file[MAX_PATH_LONG];
  WCHAR missingDir[MAX_PATH_LONG];
  WCHAR value[16];
  UINT length;

  if (!UnitCreateTempDir(root,_countof(root),L"inidefaults"))
    return 1;
  swprintf_s(file,_countof(file),L"%ls\\settings.ini",root);
  swprintf_s(missingDir,_countof(missingDir),L"%ls\\absent\\settings.ini",root);

  length = IniFile_GetString(file,L"Sec",L"Key",L"fallback",
                             value,_countof(value));
  Check(length == 8 && wcscmp(value,L"fallback") == 0,
        L"missing file returns the default");
  Check(!UnitFileExists(file),L"reading does not create the file");

  length = IniFile_GetString(file,L"Sec",L"Key",NULL,
                             value,_countof(value));
  Check(length == 0 && value[0] == L'\0',
        L"NULL default is treated as empty");

  Check(IniFile_SetString(file,L"Sec",L"Text",L"abcdefghijklmnop") &&
        IniFile_GetString(file,L"Sec",L"Text",L"",value,8) == 7 &&
        wcscmp(value,L"abcdefg") == 0,
        L"string is truncated to the destination size");

  Check(IniFile_GetString(file,L"Sec",L"Text",L"",NULL,16) == 0,
        L"NULL destination returns zero");
  Check(IniFile_GetString(file,L"Sec",L"Text",L"",value,0) == 0,
        L"zero size returns zero");

  IniFile_SetString(file,L"Sec",L"Pos",L"+42");
  IniFile_SetString(file,L"Sec",L"Neg",L"-7");
  IniFile_SetString(file,L"Sec",L"Tail",L"12abc");
  IniFile_SetString(file,L"Sec",L"Space",L"  9  ");
  Check(IniFile_GetInt(file,L"Sec",L"Pos",1) == 42,
        L"leading plus is accepted");
  Check(IniFile_GetInt(file,L"Sec",L"Neg",1) == (UINT)-7,
        L"negative integer is returned as unsigned");
  Check(IniFile_GetInt(file,L"Sec",L"Tail",1) == 12,
        L"digits stop at the first non-digit");
  Check(IniFile_GetInt(file,L"Sec",L"Space",1) == 9,
        L"surrounding spaces are ignored");
  Check(IniFile_GetInt(file,L"Sec",L"Absent",99) == 99,
        L"missing key returns the default");
  Check(IniFile_GetInt(missingDir,L"Sec",L"Absent",77) == 77,
        L"missing file returns the integer default");

  Check(!IniFile_SetString(missingDir,L"Sec",L"K",L"v"),
        L"writing into a missing directory fails");
  Check(!IniFile_SetSection(missingDir,L"Sec",L"K=v\0"),
        L"section write into a missing directory fails");

  UnitRemoveTree(root);
  return UnitFinish();
}
