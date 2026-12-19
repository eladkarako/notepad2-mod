// uses: IniFile.c, PathHelper.c
//
// IniFile parsing of malformed and unusual lines: missing brackets, empty
// names, keys without values, comments with indentation, key-like lines before
// any section, duplicate headers and surrounding whitespace.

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
    L"Orphan=ignored\r\n"
    L"[Broken\r\n"
    L"Inside=no\r\n"
    L"[  Spaced Section  ]\r\n"
    L"  Name With Spaces  =  value with spaces  \r\n"
    L"=missing-name\r\n"
    L"NoEqualsHere\r\n"
    L"  ; indented comment\r\n"
    L"Empty=\r\n"
    L"[Spaced Section]\r\n"
    L"Second=2\r\n"
    L"[]\r\n"
    L"EmptyNameKey=yes\r\n";

  if (!UnitCreateTempDir(root,_countof(root),L"inimalformed"))
    return 1;
  swprintf_s(file,_countof(file),L"%ls\\settings.ini",root);
  Check(UnitWriteUnicodeFile(file,text),L"malformed test file written");

  IniFile_GetString(file,L"Broken",L"Orphan",L"default",value,_countof(value));
  Check(wcscmp(value,L"default") == 0,
        L"a line before any section belongs to no section");

  IniFile_GetString(file,L"Spaced Section",L"Name With Spaces",
                    L"",value,_countof(value));
  Check(wcscmp(value,L"value with spaces") == 0,
        L"surrounding spaces are trimmed from names, values and headers");

  IniFile_GetString(file,L"Spaced Section",L"Inside",L"missing",
                    value,_countof(value));
  Check(wcscmp(value,L"missing") == 0,
        L"a header missing its closing bracket is not a section");

  IniFile_GetString(file,L"Spaced Section",L"",L"unused",
                    value,_countof(value));
  Check(wcscmp(value,L"unused") == 0,L"an empty key name is not parsed");

  IniFile_GetString(file,L"Spaced Section",L"Empty",L"absent",
                    value,_countof(value));
  Check(wcscmp(value,L"") == 0,L"an empty value is found rather than defaulted");

  IniFile_GetString(file,L"Spaced Section",L"Second",L"missing",
                    value,_countof(value));
  Check(wcscmp(value,L"missing") == 0,
        L"the first matching duplicate section wins");

  IniFile_GetString(file,L"",L"EmptyNameKey",L"missing",value,_countof(value));
  Check(wcscmp(value,L"yes") == 0,L"an empty section name can be addressed");

  IniFile_GetSection(file,L"Spaced Section",section,_countof(section));
  Check(wcscmp(section,L"Name With Spaces=value with spaces") == 0 &&
        wcscmp(section + 35,L"Empty=") == 0,
        L"malformed lines are skipped in section dumps");

  Check(IniFile_SetString(file,L"Spaced Section",L"Empty",L"now"),
        L"an empty value can be updated");
  IniFile_GetString(file,L"Spaced Section",L"Empty",L"",value,_countof(value));
  Check(wcscmp(value,L"now") == 0,L"updated empty value reads back");

  Check(IniFile_SetString(file,L"Spaced Section",L"NoEqualsHere",L"added"),
        L"a key can be added next to a malformed line");
  Check(UnitReadUnicodeContains(file,L"NoEqualsHere=added\r\n"),
        L"the malformed line is not mistaken for the new key");

  UnitRemoveTree(root);
  return UnitFinish();
}
