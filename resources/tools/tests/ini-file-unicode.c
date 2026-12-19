// uses: IniFile.c, PathHelper.c
//
// IniFile reads UTF-16 LE and UTF-8 BOM files, accepts LF-only input and
// writes UTF-16 LE with a BOM and CRLF.

#include "unit_test.h"
#include "IniFile.h"
#include "PathHelper.h"

int wmain(void)
{
  WCHAR root[MAX_PATH_LONG];
  WCHAR file[MAX_PATH_LONG];
  WCHAR value[128];
  static const char utf8Text[] =
    "\xEF\xBB\xBF[Sec]\n"
    "Cafe=caf\xC3\xA9\n"
    "Kana=\xE3\x81\x8B\xE3\x81\xAA\n";
  static const WCHAR unicodeText[] =
    L"[Sec]\r\n"
    L"Wide=na\x00EFve\r\n";

  if (!UnitCreateTempDir(root,_countof(root),L"iniunicode"))
    return 1;
  swprintf_s(file,_countof(file),L"%ls\\settings.ini",root);

  Check(UnitWriteFile(file,utf8Text,(DWORD)(sizeof(utf8Text) - 1)),
        L"UTF-8 BOM file written");
  IniFile_GetString(file,L"Sec",L"Cafe",L"",value,_countof(value));
  Check(wcscmp(value,L"caf\u00E9") == 0,
        L"UTF-8 BOM value is decoded");
  IniFile_GetString(file,L"Sec",L"Kana",L"",value,_countof(value));
  Check(wcscmp(value,L"\u304B\u306A") == 0,
        L"UTF-8 BOM non-Latin text is decoded");

  Check(IniFile_SetString(file,L"Sec",L"New",L"\u00FCber"),
        L"UTF-8 source is updated");
  Check(UnitReadUnicodeContains(file,L"New=\u00FCber\r\n"),
        L"written file is UTF-16 with the Unicode update");
  Check(UnitReadUnicodeContains(file,L"Cafe=caf\u00E9\r\n") &&
        UnitReadUnicodeContains(file,L"Kana=\u304B\u306A\r\n"),
        L"existing Unicode values survive the rewrite");

  Check(UnitWriteUnicodeFile(file,unicodeText),
        L"UTF-16 file with LF-less value written");
  IniFile_GetString(file,L"Sec",L"Wide",L"",value,_countof(value));
  Check(wcscmp(value,L"na\x00EFve") == 0,
        L"UTF-16 BOM file is decoded");

  UnitRemoveTree(root);
  return UnitFinish();
}
