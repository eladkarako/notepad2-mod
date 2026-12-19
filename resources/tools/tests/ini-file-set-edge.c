// uses: IniFile.c, PathHelper.c
//
// IniFile write edge cases: creating sections on a missing file, null section
// deletion, duplicate keys, preserving spacing before the equals sign, values
// containing '=' and ';', empty values, LF-only source files and comments in
// otherwise empty sections.

#include "unit_test.h"
#include "IniFile.h"
#include "PathHelper.h"

int wmain(void)
{
  WCHAR root[MAX_PATH_LONG];
  WCHAR file[MAX_PATH_LONG];
  WCHAR missing[MAX_PATH_LONG];
  WCHAR value[128];
  WCHAR section[512];
  static const WCHAR lfText[] =
    L"[Alpha]\n"
    L"  Spaced  =  old  \n"
    L"Equation=a=b=c\n"
    L"; keep me\n";

  if (!UnitCreateTempDir(root,_countof(root),L"inisetedge"))
    return 1;
  swprintf_s(file,_countof(file),L"%ls\\settings.ini",root);
  swprintf_s(missing,_countof(missing),L"%ls\\missing.ini",root);

  Check(IniFile_SetSection(missing,L"Sec",NULL),
        L"deleting a section from a missing file succeeds");
  Check(!UnitFileExists(missing),
        L"deleting a section does not create the file");

  Check(IniFile_SetSection(missing,L"Sec",L"A=1\0B=2\0"),
        L"setting a section on a missing file creates it");
  IniFile_GetString(missing,L"Sec",L"B",L"",value,_countof(value));
  Check(wcscmp(value,L"2") == 0 && UnitFileExists(missing),
        L"the newly created section is readable");

  // Write the LF-only content as UTF-16 with a BOM.
  {
    WCHAR *unicodeBuffer = (WCHAR *)malloc((wcslen(lfText) + 1) * sizeof(WCHAR));
    if (unicodeBuffer == NULL)
      return 1;
    unicodeBuffer[0] = 0xFEFF;
    memcpy(unicodeBuffer + 1,lfText,wcslen(lfText) * sizeof(WCHAR));
    Check(UnitWriteFile(file,unicodeBuffer,
            (DWORD)((wcslen(lfText) + 1) * sizeof(WCHAR))),
          L"UTF-16 LF-only file written");
    free(unicodeBuffer);
  }

  IniFile_GetString(file,L"Alpha",L"Equation",L"",value,_countof(value));
  Check(wcscmp(value,L"a=b=c") == 0,
        L"value may contain multiple equals signs");
  IniFile_GetString(file,L"Alpha",L"Spaced",L"",value,_countof(value));
  Check(wcscmp(value,L"old") == 0,
        L"spaced key name and value are trimmed");

  Check(IniFile_SetString(file,L"Alpha",L"Spaced",L"new"),
        L"updating a spaced key succeeds");
  Check(UnitReadUnicodeContains(file,L"  Spaced  =new\r\n") &&
        !UnitReadUnicodeContains(file,L"  Spaced  =  old  "),
        L"update keeps the original prefix through the equals sign");
  Check(UnitReadUnicodeContains(file,L"Equation=a=b=c\r\n") &&
        UnitReadUnicodeContains(file,L"; keep me\r\n"),
        L"LF-only input is rewritten as CRLF and keeps other lines");

  Check(IniFile_SetString(file,L"Alpha",L"Empty",L""),
        L"writing an empty value succeeds");
  IniFile_GetString(file,L"Alpha",L"Empty",L"missing",value,_countof(value));
  Check(wcscmp(value,L"") == 0 &&
        UnitReadUnicodeContains(file,L"Empty=\r\n"),
        L"empty value is stored and read back without the default");

  Check(IniFile_SetString(file,L"Alpha",L"Semi",L"x;y ; z"),
        L"writing a value with semicolons succeeds");
  IniFile_GetString(file,L"Alpha",L"Semi",L"",value,_countof(value));
  Check(wcscmp(value,L"x;y ; z") == 0,L"semantics inside values are preserved");

  IniFile_GetString(file,L"Alpha",L"Spaced",L"",value,_countof(value));
  Check(IniFile_SetString(file,L"Alpha",L"spaced",L"update") &&
        IniFile_GetString(file,L"Alpha",L"SPACED",L"",value,_countof(value)) &&
        wcscmp(value,L"update") == 0,
        L"key updates match case-insensitively");

  Check(IniFile_SetSection(file,L"Beta",L""),
        L"appending an empty section succeeds");
  IniFile_GetString(file,L"Beta",L"Key",L"missing",value,_countof(value));
  Check(wcscmp(value,L"missing") == 0 &&
        UnitReadUnicodeContains(file,L"[Beta]\r\n"),
        L"empty appended section exists but has no keys");

  Check(IniFile_SetString(file,L"Beta",L"Key",L"1"),
        L"adding a key to an empty section succeeds");
  IniFile_GetString(file,L"Beta",L"Key",L"",value,_countof(value));
  Check(wcscmp(value,L"1") == 0,L"key in formerly empty section reads back");

  // A duplicate key added by hand: updates hit the first occurrence.
  {
    static const WCHAR duplicates[] =
      L"[Dup]\r\nFirst=one\r\nFirst=two\r\n";
    Check(UnitWriteUnicodeFile(file,duplicates),L"duplicate key file written");
    IniFile_GetString(file,L"Dup",L"First",L"",value,_countof(value));
    Check(wcscmp(value,L"one") == 0,L"first duplicate key wins on read");
    Check(IniFile_SetString(file,L"Dup",L"First",L"changed"),
          L"duplicate key update succeeds");
    Check(UnitReadUnicodeContains(file,L"First=changed\r\nFirst=two\r\n"),
          L"only the first duplicate key is replaced");
    IniFile_GetSection(file,L"Dup",section,_countof(section));
    Check(wcscmp(section,L"First=changed") == 0 &&
          wcscmp(section + 14,L"First=two") == 0,
          L"both duplicate keys remain visible in the section dump");
  }

  UnitRemoveTree(root);
  return UnitFinish();
}
