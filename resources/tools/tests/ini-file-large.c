// uses: IniFile.c, PathHelper.c
//
// IniFile behaviour with many lines (forcing line-array growth) and with an
// oversized file that exceeds the documented 32 MiB read limit.

#include "unit_test.h"
#include "IniFile.h"
#include "PathHelper.h"

#define KEY_COUNT 260
#define INI_LIMIT ((DWORD)32 * 1024 * 1024)

int wmain(void)
{
  WCHAR root[MAX_PATH_LONG];
  WCHAR file[MAX_PATH_LONG];
  WCHAR bigFile[MAX_PATH_LONG];
  WCHAR name[32];
  WCHAR value[64];
  WCHAR section[32768];
  int i;
  DWORD returnedA = 0;
  DWORD returnedB = 0;

  if (!UnitCreateTempDir(root,_countof(root),L"inilarge"))
    return 1;
  swprintf_s(file,_countof(file),L"%ls\\many.ini",root);
  swprintf_s(bigFile,_countof(bigFile),L"%ls\\oversized.ini",root);

  Check(IniFile_SetString(file,L"Many",L"Key000",L"value000"),
        L"first key creates the file");
  for (i = 1; i < KEY_COUNT; i++) {
    swprintf_s(name,_countof(name),L"Key%03d",i);
    swprintf_s(value,_countof(value),L"value%03d",i);
    if (!IniFile_SetString(file,L"Many",name,value)) {
      Check(FALSE,L"incremental key insert succeeds");
      break;
    }
  }
  Check(i == KEY_COUNT,L"all incremental keys were inserted");

  IniFile_GetString(file,L"Many",L"Key000",L"",value,_countof(value));
  Check(wcscmp(value,L"value000") == 0,L"first key survives array growth");
  IniFile_GetString(file,L"Many",L"Key259",L"",value,_countof(value));
  Check(wcscmp(value,L"value259") == 0,L"last key is readable after growth");
  IniFile_GetString(file,L"Many",L"KEY130",L"",value,_countof(value));
  Check(wcscmp(value,L"value130") == 0,L"middle key lookup is case-insensitive");

  returnedA = IniFile_GetSection(file,L"Many",section,_countof(section));
  Check(returnedA > 0 && returnedA < _countof(section),
        L"large section dump fits the buffer");
  {
    WCHAR *p = section;
    int entries = 0;
    while (*p != L'\0') {
      entries++;
      p += wcslen(p) + 1;
    }
    Check(entries == KEY_COUNT,L"section dump contains every key exactly once");
  }

  Check(IniFile_SetString(file,L"Many",L"Key130",NULL),
        L"deleting a middle key succeeds");
  IniFile_GetString(file,L"Many",L"Key130",L"gone",value,_countof(value));
  Check(wcscmp(value,L"gone") == 0,L"deleted middle key is gone");
  IniFile_GetString(file,L"Many",L"Key129",L"",value,_countof(value));
  IniFile_GetString(file,L"Many",L"Key131",L"",value,_countof(value));
  Check(wcscmp(value,L"value131") == 0,L"neighbors survive deletion");
  returnedB = IniFile_GetSection(file,L"Many",section,_countof(section));
  Check(returnedB < returnedA,L"section dump shrinks after deleting a key");

  Check(IniFile_SetSection(file,L"Many",L"Replaced=yes\0"),
        L"replacing the large section succeeds");
  IniFile_GetString(file,L"Many",L"Key000",L"gone",value,_countof(value));
  Check(wcscmp(value,L"gone") == 0 &&
        IniFile_GetString(file,L"Many",L"Replaced",L"",value,_countof(value)) &&
        wcscmp(value,L"yes") == 0,
        L"replacement removes old keys and installs the new one");

  // A file larger than the read limit is rejected as an input file; reads
  // return defaults and writes fail without truncating it.
  {
    HANDLE handle = CreateFileW(bigFile,GENERIC_READ | GENERIC_WRITE,0,NULL,
                       CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
    LARGE_INTEGER end;
    BOOL created = FALSE;
    if (handle != INVALID_HANDLE_VALUE) {
      end.QuadPart = (LONGLONG)INI_LIMIT + 1;
      created = SetFilePointerEx(handle,end,NULL,FILE_BEGIN) != 0 &&
                SetEndOfFile(handle) != 0;
      CloseHandle(handle);
    }
    Check(created,L"oversized test file created");
  }
  IniFile_GetString(bigFile,L"Sec",L"Key",L"fallback",value,_countof(value));
  Check(wcscmp(value,L"fallback") == 0,
        L"oversized file reads return the default");
  Check(!IniFile_SetString(bigFile,L"Sec",L"Key",L"x"),
        L"oversized file writes fail");
  {
    HANDLE handle = CreateFileW(bigFile,GENERIC_READ,FILE_SHARE_READ,NULL,
                       OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
    LARGE_INTEGER size;
    BOOL unchanged = handle != INVALID_HANDLE_VALUE &&
                     GetFileSizeEx(handle,&size) &&
                     size.QuadPart == (LONGLONG)INI_LIMIT + 1;
    if (handle != INVALID_HANDLE_VALUE)
      CloseHandle(handle);
    Check(unchanged,L"failed oversized write leaves the file size untouched");
  }

  UnitRemoveTree(root);
  return UnitFinish();
}
