// uses: IniFile.c, PathHelper.c
//
// IniFile quote handling matches the profile API: spaces are trimmed first,
// one pair of surrounding quotes is removed on read, and the raw file keeps
// the stored text.

#include "unit_test.h"
#include "IniFile.h"
#include "PathHelper.h"

int wmain(void)
{
  WCHAR root[MAX_PATH_LONG];
  WCHAR file[MAX_PATH_LONG];
  WCHAR value[128];
  WCHAR section[256];

  if (!UnitCreateTempDir(root,_countof(root),L"iniquotes"))
    return 1;
  swprintf_s(file,_countof(file),L"%ls\\settings.ini",root);

  IniFile_SetString(file,L"Sec",L"Plain",L"\"hello\"");
  IniFile_GetString(file,L"Sec",L"Plain",L"",value,_countof(value));
  Check(wcscmp(value,L"hello") == 0,L"surrounding quotes are removed");

  IniFile_SetString(file,L"Sec",L"Empty",L"\"\"");
  IniFile_GetString(file,L"Sec",L"Empty",L"keep",value,_countof(value));
  Check(value[0] == L'\0',L"empty quoted value reads as empty");

  IniFile_SetString(file,L"Sec",L"One",L"\"");
  IniFile_GetString(file,L"Sec",L"One",L"",value,_countof(value));
  Check(wcscmp(value,L"\"") == 0,L"single quote is not removed");

  IniFile_SetString(file,L"Sec",L"Odd",L"\"a\"b\"");
  IniFile_GetString(file,L"Sec",L"Odd",L"",value,_countof(value));
  Check(wcscmp(value,L"a\"b") == 0,
        L"only the outer quote pair is removed");

  IniFile_SetString(file,L"Sec",L"Spaces",L"  \" padded \"  ");
  IniFile_GetString(file,L"Sec",L"Spaces",L"",value,_countof(value));
  Check(wcscmp(value,L" padded ") == 0,
        L"spaces outside quotes are trimmed, inner spaces kept");

  Check(IniFile_GetSection(file,L"Sec",section,_countof(section)) > 0 &&
        wcsstr(section,L"Plain=\"hello\"") != NULL,
        L"section dump keeps the quotes stored in the file");

  IniFile_SetString(file,L"Sec",L"Plain",L"plain");
  IniFile_SetString(file,L"Sec",L"Note",L"a \" b");
  IniFile_GetString(file,L"Sec",L"Note",L"",value,_countof(value));
  Check(wcscmp(value,L"a \" b") == 0,
        L"quotes in the middle are preserved");

  UnitRemoveTree(root);
  return UnitFinish();
}
