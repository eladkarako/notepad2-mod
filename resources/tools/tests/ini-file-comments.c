// uses: IniFile.c, PathHelper.c
//
// IniFile preserves comments, blank lines and key order while editing keys;
// semicolons only start comments at the beginning of a line.

#include "unit_test.h"
#include "IniFile.h"
#include "PathHelper.h"

int wmain(void)
{
  WCHAR root[MAX_PATH_LONG];
  WCHAR file[MAX_PATH_LONG];
  WCHAR value[128];
  WCHAR section[512];
  static const WCHAR text[] =
    L"; file comment\r\n"
    L"\r\n"
    L"[Sec]\r\n"
    L"; section comment\r\n"
    L"First=1\r\n"
    L"\r\n"
    L"Second=2\r\n"
    L"; trailing comment\r\n"
    L"Third=3 ; inline\r\n"
    L"\r\n"
    L"[Sec] trailing text\r\n"
    L"Fourth=4\r\n";

  if (!UnitCreateTempDir(root,_countof(root),L"inicomments"))
    return 1;
  swprintf_s(file,_countof(file),L"%ls\\settings.ini",root);
  Check(UnitWriteUnicodeFile(file,text),L"test file written");

  IniFile_GetString(file,L"Sec",L"Third",L"",value,_countof(value));
  Check(wcscmp(value,L"3 ; inline") == 0,
        L"inline semicolon stays part of the value");

  IniFile_GetString(file,L"Sec",L"Fourth",L"missing",value,_countof(value));
  Check(wcscmp(value,L"missing") == 0,
        L"a later header with trailing text ends the section");

  Check(IniFile_SetString(file,L"Sec",L"New",L"x"),
        L"new key inserted in the section");
  Check(IniFile_GetSection(file,L"Sec",section,_countof(section)) == 40 &&
        wcscmp(section,L"First=1") == 0 &&
        wcscmp(section + 8,L"Second=2") == 0 &&
        wcscmp(section + 17,L"Third=3 ; inline") == 0 &&
        wcscmp(section + 34,L"New=x") == 0,
        L"new key goes after the last key in the section");

  Check(IniFile_SetString(file,L"Sec",L"First",L"one"),
        L"existing key updated");
  Check(IniFile_SetString(file,L"Sec",L"Second",NULL),
        L"existing key deleted");
  Check(UnitReadUnicodeContains(file,L"; file comment\r\n\r\n[Sec]\r\n") &&
        UnitReadUnicodeContains(file,L"; section comment\r\n") &&
        UnitReadUnicodeContains(file,L"; trailing comment\r\n"),
        L"comments and blank lines survive edits");
  Check(UnitReadUnicodeContains(file,L"First=one\r\n") &&
        !UnitReadUnicodeContains(file,L"Second=2"),
        L"updated value replaced and deleted key removed");

  IniFile_GetString(file,L"Sec",L"Fourth",L"missing",value,_countof(value));
  Check(wcscmp(value,L"missing") == 0,
        L"the later duplicate header remains separate");

  UnitRemoveTree(root);
  return UnitFinish();
}
