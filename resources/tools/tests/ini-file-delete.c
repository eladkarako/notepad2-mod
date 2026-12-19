// uses: IniFile.c, PathHelper.c
//
// Deleting keys and sections removes only the requested text and succeeds
// without creating a file when there is nothing to change.

#include "unit_test.h"
#include "IniFile.h"
#include "PathHelper.h"

int wmain(void)
{
  WCHAR root[MAX_PATH_LONG];
  WCHAR file[MAX_PATH_LONG];
  WCHAR value[128];
  WCHAR section[256];

  if (!UnitCreateTempDir(root,_countof(root),L"inidelete"))
    return 1;
  swprintf_s(file,_countof(file),L"%ls\\settings.ini",root);

  Check(IniFile_SetString(file,L"Absent",L"Key",NULL),
        L"deleting from a missing file succeeds");
  Check(!UnitFileExists(file),
        L"deleting from a missing file does not create it");

  IniFile_SetString(file,L"Sec",L"Keep",L"yes");
  IniFile_SetString(file,L"Sec",L"Drop",L"no");
  IniFile_SetString(file,L"Other",L"Stay",L"1");
  Check(IniFile_SetString(file,L"Sec",L"Drop",NULL),
        L"deleting an existing key succeeds");
  IniFile_GetString(file,L"Sec",L"Drop",L"gone",value,_countof(value));
  Check(wcscmp(value,L"gone") == 0,L"deleted key returns the default");
  IniFile_GetString(file,L"Sec",L"Keep",L"",value,_countof(value));
  Check(wcscmp(value,L"yes") == 0,L"sibling key survives");
  IniFile_GetString(file,L"Other",L"Stay",L"",value,_countof(value));
  Check(wcscmp(value,L"1") == 0,L"other section survives");

  Check(IniFile_SetString(file,L"Sec",L"AbsentKey",NULL),
        L"deleting an absent key succeeds");
  IniFile_GetString(file,L"Sec",L"Keep",L"",value,_countof(value));
  Check(wcscmp(value,L"yes") == 0,L"absent-key delete leaves the section intact");

  Check(IniFile_SetSection(file,L"MissingSection",NULL),
        L"deleting a missing section succeeds");
  Check(UnitReadUnicodeContains(file,L"[Sec]"),
        L"file still exists after deleting missing section");

  Check(IniFile_SetSection(file,L"Other",NULL),
        L"deleting an existing section succeeds");
  IniFile_GetString(file,L"Other",L"Stay",L"gone",value,_countof(value));
  Check(wcscmp(value,L"gone") == 0,L"deleted section has no keys");
  Check(IniFile_GetSection(file,L"Other",section,_countof(section)) == 0 &&
        section[0] == L'\0',
        L"deleted section dumps as empty");
  Check(UnitReadUnicodeContains(file,L"[Sec]") &&
        !UnitReadUnicodeContains(file,L"[Other]"),
        L"only the deleted section header is gone");

  UnitRemoveTree(root);
  return UnitFinish();
}
