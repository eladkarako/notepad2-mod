// uses: IniFile.c, PathHelper.c
//
// IniFile section enumeration and replacement handle empty sections, missing
// sections, comment removal and small buffers.

#include "unit_test.h"
#include "IniFile.h"
#include "PathHelper.h"

int wmain(void)
{
  WCHAR root[MAX_PATH_LONG];
  WCHAR file[MAX_PATH_LONG];
  WCHAR section[64];
  static const WCHAR entries[] = L"One=1\0Two=2\0Three=3\0";
  static const WCHAR text[] =
    L"[Sec]\r\n"
    L"; comment inside\r\n"
    L"A=1\r\n"
    L"B=2\r\n";

  if (!UnitCreateTempDir(root,_countof(root),L"inisections"))
    return 1;
  swprintf_s(file,_countof(file),L"%ls\\settings.ini",root);
  Check(UnitWriteUnicodeFile(file,text),L"test file written");

  Check(IniFile_GetSection(file,L"Sec",NULL,64) == 0,
        L"NULL buffer returns zero");
  Check(IniFile_GetSection(file,L"Sec",section,0) == 0,
        L"zero capacity returns zero");
  Check(IniFile_GetSection(file,L"Absent",section,_countof(section)) == 0 &&
        section[0] == L'\0',
        L"missing section dumps as empty");

  Check(IniFile_GetSection(file,L"Sec",section,_countof(section)) == 8 &&
        wcscmp(section,L"A=1") == 0 &&
        wcscmp(section + 4,L"B=2") == 0,
        L"section dump lists entries in order");

  Check(IniFile_GetSection(file,L"Sec",section,7) == 4,
        L"small buffer keeps whole entries that fit");
  Check(wcscmp(section,L"A=1") == 0 && section[4] == L'\0',
        L"small buffer stops before an entry that does not fit");

  Check(IniFile_SetSection(file,L"Sec",entries),
        L"section body replaced");
  Check(IniFile_GetSection(file,L"Sec",section,_countof(section)) == 20 &&
        wcscmp(section,L"One=1") == 0 &&
        wcscmp(section + 6,L"Two=2") == 0 &&
        wcscmp(section + 12,L"Three=3") == 0,
        L"replacement entries enumerated");
  Check(!UnitReadUnicodeContains(file,L"; comment inside") &&
        !UnitReadUnicodeContains(file,L"A=1"),
        L"old body including comments is removed");

  Check(IniFile_SetSection(file,L"Sec",L""),
        L"replacing with an empty list succeeds");
  Check(IniFile_GetSection(file,L"Sec",section,_countof(section)) == 0,
        L"empty replacement leaves an empty section");
  Check(UnitReadUnicodeContains(file,L"[Sec]"),
        L"empty replacement keeps the header");

  Check(IniFile_SetSection(file,L"Created",entries),
        L"new section is appended");
  IniFile_GetString(file,L"Created",L"Two",L"",section,_countof(section));
  Check(wcscmp(section,L"2") == 0 && UnitReadUnicodeContains(file,L"[Created]"),
        L"appended section is readable");

  UnitRemoveTree(root);
  return UnitFinish();
}
