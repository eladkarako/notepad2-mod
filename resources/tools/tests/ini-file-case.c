// uses: IniFile.c, PathHelper.c
//
// IniFile section and key names are case-insensitive, surrounding whitespace
// is ignored, and updates preserve the spelling from the file.

#include "unit_test.h"
#include "IniFile.h"
#include "PathHelper.h"

int wmain(void)
{
  WCHAR root[MAX_PATH_LONG];
  WCHAR file[MAX_PATH_LONG];
  WCHAR value[128];
  static const WCHAR text[] =
    L"[  Mixed Section  ]\r\n"
    L"  MyKey  =  value  \r\n"
    L"OTHER=first\r\n"
    L"Other=second\r\n";

  if (!UnitCreateTempDir(root,_countof(root),L"inicase"))
    return 1;
  swprintf_s(file,_countof(file),L"%ls\\settings.ini",root);
  Check(UnitWriteUnicodeFile(file,text),L"test file written");

  IniFile_GetString(file,L"mixed section",L"mykey",L"",value,_countof(value));
  Check(wcscmp(value,L"value") == 0,
        L"section and key match case-insensitively with trimmed spaces");

  IniFile_GetString(file,L"MiXeD SeCtIoN",L"OTHER",L"",value,_countof(value));
  Check(wcscmp(value,L"first") == 0,
        L"the first duplicate key wins");

  Check(IniFile_SetString(file,L"mixed section",L"MYKEY",L"changed"),
        L"update through a different spelling");
  IniFile_GetString(file,L"Mixed Section",L"MyKey",L"",value,_countof(value));
  Check(wcscmp(value,L"changed") == 0,L"updated value reads back");
  Check(UnitReadUnicodeContains(file,L"  MyKey  =changed"),
        L"update keeps the original key spelling and indentation");

  IniFile_GetString(file,L"Absent",L"Key",L"default",value,_countof(value));
  Check(wcscmp(value,L"default") == 0,
        L"absent section returns the default");

  IniFile_SetString(file,L"New Section",L"NewKey",L"v");
  IniFile_GetString(file,L"new section",L"newkey",L"",value,_countof(value));
  Check(wcscmp(value,L"v") == 0,
        L"new section created with the requested spelling");

  UnitRemoveTree(root);
  return UnitFinish();
}
