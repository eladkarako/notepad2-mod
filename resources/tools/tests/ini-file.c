// uses: IniFile.c, PathHelper.c
//
// Tests for IniFile.c, the long-path replacement for the Windows profile API:
// the same file format and semantics, but able to read and write a settings
// file at or beyond MAX_PATH. The last block compares the engine with
// GetPrivateProfileString / GetPrivateProfileSection on the shipped reference
// configuration, so the two stay interchangeable for ordinary paths.
// Built and run by `node tools.js test`.

#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include "IniFile.h"
#include "PathHelper.h"

static int failures;

static void Expect(BOOL condition, const wchar_t *label)
{
  if (condition) {
    wprintf(L"ok   %ls\n", label);
  }
  else {
    wprintf(L"FAIL %ls\n", label);
    failures++;
  }
}

static void ToExtended(const wchar_t *plain, wchar_t *extended)
{
  wcscpy(extended, L"\\\\?\\");
  wcscat(extended, plain);
}

static void DeleteTestFile(const wchar_t *path)
{
  wchar_t extended[MAX_PATH_LONG];
  ToExtended(path, extended);
  DeleteFileW(extended);
}

// Remove the directory and everything below it, deepest component first.
static void RemoveTree(const wchar_t *plain)
{
  wchar_t extended[MAX_PATH_LONG];
  size_t i;

  ToExtended(plain, extended);
  for (i = wcslen(extended); i > 7; i--) {
    if (extended[i] == L'\\' || extended[i] == L'\0') {
      wchar_t saved = extended[i];
      extended[i] = L'\0';
      RemoveDirectoryW(extended);
      extended[i] = saved;
    }
  }
}

// Read a whole file as UTF-16 code units. Returns NULL on failure.
static wchar_t *ReadWholeFile(const wchar_t *path, DWORD *pcbData)
{
  HANDLE h = PathCreateFile(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE,
                            NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
  DWORD cbSize, cbRead;
  wchar_t *text;

  if (h == INVALID_HANDLE_VALUE)
    return NULL;

  cbSize = GetFileSize(h, NULL);
  if (cbSize == INVALID_FILE_SIZE) {
    CloseHandle(h);
    return NULL;
  }

  text = (wchar_t *)HeapAlloc(GetProcessHeap(), 0, (size_t)cbSize + sizeof(wchar_t));
  if (text == NULL) {
    CloseHandle(h);
    return NULL;
  }

  if (cbSize > 0 &&
      (!ReadFile(h, text, cbSize, &cbRead, NULL) || cbRead != cbSize)) {
    HeapFree(GetProcessHeap(), 0, text);
    CloseHandle(h);
    return NULL;
  }
  CloseHandle(h);

  // Terminate the buffer so wide-string helpers can be used on it.
  ((char *)text)[cbSize] = 0;
  ((char *)text)[cbSize + 1] = 0;
  *pcbData = cbSize;
  return text;
}

static BOOL Contains(const wchar_t *text, const wchar_t *needle)
{
  return wcsstr(text, needle) != NULL;
}

// The n-th entry of a GetPrivateProfileSection-style multi-string.
static const wchar_t *EntryAt(const wchar_t *buffer, int index)
{
  while (index-- > 0)
    buffer += wcslen(buffer) + 1;
  return buffer;
}

// The engine must write UTF-16 LE with a byte order mark and CRLF endings.
static BOOL HasUnicodeHeaderAndCrlf(const wchar_t *path)
{
  DWORD cbData;
  wchar_t *text = ReadWholeFile(path, &cbData);
  const unsigned char *raw = (const unsigned char *)text;
  DWORD i;
  BOOL ok = FALSE;

  if (text == NULL || cbData < 4)
    goto done;
  if (raw[0] != 0xFF || raw[1] != 0xFE)
    goto done;

  for (i = 2; i + 1 < cbData; i += 2) {
    if (text[i / 2] == L'\n' && (i < 4 || text[i / 2 - 1] != L'\r'))
      goto done;
  }
  ok = TRUE;

done:
  HeapFree(GetProcessHeap(), 0, text);
  return ok;
}

int wmain(void)
{
  wchar_t shortFile[MAX_PATH_LONG];
  wchar_t deep[MAX_PATH_LONG];
  wchar_t deepFile[MAX_PATH_LONG];
  wchar_t extended[MAX_PATH_LONG];
  wchar_t value[MAX_PATH_LONG];
  wchar_t section[16384];
  wchar_t temp[MAX_PATH_LONG];
  DWORD dwPid = GetCurrentProcessId();
  DWORD cbData;
  wchar_t *raw;
  int i;

  if (GetTempPathW(MAX_PATH_LONG, temp) == 0) {
    wprintf(L"FAIL temp path\n");
    return 1;
  }

  //---------------------------------------------------------------------------
  // A short file: semantics that must match the profile API.
  //---------------------------------------------------------------------------
  wcscpy(shortFile, temp);
  wcscat(shortFile, L"np2ini-short-");
  _itow((int)dwPid, shortFile + wcslen(shortFile), 10);
  wcscat(shortFile, L".ini");
  DeleteTestFile(shortFile);

  // A missing file yields the default and does not create the file.
  wcscpy(value, L"unchanged");
  Expect(IniFile_GetString(shortFile, L"Settings", L"Missing", L"fallback",
                           value, MAX_PATH_LONG) == 8 &&
         wcscmp(value, L"fallback") == 0,
         L"missing file returns the default");
  Expect(!PathFileExistsLong(shortFile), L"reading does not create the file");

  // Adding a key creates the section header too.
  Expect(IniFile_SetString(shortFile, L"Settings", L"Key1", L"value1"),
         L"create key in a new file");
  Expect(PathFileExistsLong(shortFile), L"writing creates the file");
  Expect(HasUnicodeHeaderAndCrlf(shortFile),
         L"file is UTF-16 LE with a BOM and CRLF endings");

  IniFile_GetString(shortFile, L"Settings", L"Key1", L"", value, MAX_PATH_LONG);
  Expect(wcscmp(value, L"value1") == 0, L"round trip");

  // Names and sections are case-insensitive.
  IniFile_GetString(shortFile, L"settings", L"key1", L"", value, MAX_PATH_LONG);
  Expect(wcscmp(value, L"value1") == 0, L"case-insensitive lookup");

  // One pair of surrounding quotes is removed on read, like the profile API.
  Expect(IniFile_SetString(shortFile, L"Settings", L"Quoted", L"\"hello\""),
         L"write quoted value");
  IniFile_GetString(shortFile, L"Settings", L"Quoted", L"", value, MAX_PATH_LONG);
  Expect(wcscmp(value, L"hello") == 0, L"one pair of quotes removed on read");

  // The raw file keeps the quotes, so the profile API would read them the same.
  raw = ReadWholeFile(shortFile, &cbData);
  Expect(raw != NULL && Contains(raw, L"Quoted=\"hello\""),
         L"quotes are stored in the file");
  HeapFree(GetProcessHeap(), 0, raw);

  // Integers parse, and a missing or non-numeric value yields the default.
  IniFile_SetString(shortFile, L"Settings", L"Number", L"42");
  IniFile_SetString(shortFile, L"Settings", L"Text", L"not-a-number");
  Expect(IniFile_GetInt(shortFile, L"Settings", L"Number", 7) == 42,
         L"integer value parsed");
  Expect(IniFile_GetInt(shortFile, L"Settings", L"AbsentInt", 7) == 7,
         L"missing integer returns the default");
  Expect(IniFile_GetInt(shortFile, L"Settings", L"Text", 7) == 7,
         L"non-numeric value returns the default");

  // Updating a key keeps its spelling and the comments around it.
  Expect(IniFile_SetString(shortFile, L"Settings", L"KEY1", L"new1"),
         L"update existing key");
  IniFile_GetString(shortFile, L"Settings", L"Key1", L"", value, MAX_PATH_LONG);
  Expect(wcscmp(value, L"new1") == 0, L"updated value read back");
  raw = ReadWholeFile(shortFile, &cbData);
  Expect(raw != NULL && Contains(raw, L"Key1=new1"),
         L"key spelling from the file is preserved");
  HeapFree(GetProcessHeap(), 0, raw);

  // Deleting a key removes its line and falls back to the default.
  Expect(IniFile_SetString(shortFile, L"Settings", L"Key1", NULL),
         L"delete key");
  IniFile_GetString(shortFile, L"Settings", L"Key1", L"gone", value, MAX_PATH_LONG);
  Expect(wcscmp(value, L"gone") == 0, L"deleted key returns the default");

  // A second section is appended, not merged into the first.
  Expect(IniFile_SetString(shortFile, L"Other", L"K", L"v"),
         L"append a new section");
  IniFile_GetString(shortFile, L"Other", L"K", L"", value, MAX_PATH_LONG);
  Expect(wcscmp(value, L"v") == 0, L"new section readable");

  // Section enumeration returns name=value entries, quotes kept.
  IniFile_GetString(shortFile, L"Settings", L"Quoted", L"", value, MAX_PATH_LONG);
  {
    DWORD cch = IniFile_GetSection(shortFile, L"Settings", section,
                                   sizeof(section) / sizeof(section[0]));
    Expect(cch > 0 &&
           wcscmp(EntryAt(section, 0), L"Quoted=\"hello\"") == 0 &&
           wcscmp(EntryAt(section, 1), L"Number=42") == 0 &&
           wcscmp(EntryAt(section, 2), L"Text=not-a-number") == 0,
           L"section enumeration keeps quotes");
  }

  // Replacing a section body drops the old entries but keeps the header.
  {
    static const wchar_t entries[] = L"K1=a\0K2=b\0";
    Expect(IniFile_SetSection(shortFile, L"Other", entries),
           L"replace a section body");
    Expect(IniFile_GetSection(shortFile, L"Other", section,
                              sizeof(section) / sizeof(section[0])) == 10 &&
           wcscmp(section, L"K1=a") == 0 &&
           wcscmp(section + 5, L"K2=b") == 0,
           L"replaced body enumerated");
  }

  // Clearing a section removes the header as well.
  Expect(IniFile_SetSection(shortFile, L"Other", NULL), L"clear a section");
  Expect(IniFile_GetSection(shortFile, L"Other", section,
                            sizeof(section) / sizeof(section[0])) == 0,
         L"cleared section is empty");
  IniFile_GetString(shortFile, L"Other", L"K", L"gone", value, MAX_PATH_LONG);
  Expect(wcscmp(value, L"gone") == 0, L"cleared section has no keys");

  DeleteTestFile(shortFile);

  //---------------------------------------------------------------------------
  // A deep file: the reason the engine exists.
  //---------------------------------------------------------------------------
  wcscpy(deep, temp);
  wcscat(deep, L"np2ini");
  for (i = 0; i < 10; i++)
    wcscat(deep, L"\\abcdefghijklmnopqrstuvwxyz012345");

  wcscpy(deepFile, deep);
  wcscat(deepFile, L"\\deep.ini");
  wprintf(L"deep file length = %d\n", (int)wcslen(deepFile));

  DeleteTestFile(deepFile);
  RemoveTree(deep);
  if (!PathCreateDirectoryTree(deep)) {
    wprintf(L"FAIL create tree (err %lu)\n", GetLastError());
    return 1;
  }

  Expect(IniFile_SetString(deepFile, L"Settings", L"DeepKey", L"deep-value"),
         L"write beyond MAX_PATH");
  Expect(HasUnicodeHeaderAndCrlf(deepFile),
         L"deep file is UTF-16 LE with a BOM and CRLF endings");

  IniFile_GetString(deepFile, L"Settings", L"DeepKey", L"", value, MAX_PATH_LONG);
  Expect(wcscmp(value, L"deep-value") == 0, L"read back beyond MAX_PATH");

  // Writing a second key must preserve the first.
  IniFile_SetString(deepFile, L"Settings", L"Second", L"two");
  IniFile_GetString(deepFile, L"Settings", L"DeepKey", L"", value, MAX_PATH_LONG);
  Expect(wcscmp(value, L"deep-value") == 0, L"first key survives a second write");
  Expect(IniFile_GetSection(deepFile, L"Settings", section,
                            sizeof(section) / sizeof(section[0])) > 0,
         L"deep section enumerates");

  // The profile API cannot reach this path; this is what the engine replaces.
  wcscpy(extended, deepFile);
  SetLastError(0);
  GetPrivateProfileStringW(L"Settings", L"DeepKey", L"", value, MAX_PATH_LONG,
                           extended);
  Expect(wcscmp(value, L"") == 0, L"profile API cannot read the deep file");

  DeleteTestFile(deepFile);
  RemoveTree(deep);

  //---------------------------------------------------------------------------
  // Equivalence with the profile API on the shipped reference configuration.
  // The test runs with the repository root as the working directory.
  //---------------------------------------------------------------------------
  {
    static const wchar_t *const configFile = L"resources\\config\\full\\notepad2.ini";
    static const struct {
      const wchar_t *section;
      const wchar_t *name;
    } keys[] = {
      { L"Settings", L"SaveSettings" },
      { L"Settings", L"TabWidth" },
      { L"Settings", L"NoSuchKey" },
      { L"Default Text", L"FileNameExtensions" },
      { L"Default Text", L"Default Style" },
      { L"Default Text", L"Matching Braces" },
      { L"Default Text", L"Selected Text (Colors)" },
      { L"Recent Files", L"Count" },
      { L"notepad2", L"notepad2.ini" },
      { L"Absent Section", L"Key" },
    };
    static const wchar_t *const sections[] = {
      L"Settings",
      L"Default Text",
      L"Window",
      L"Recent Files",
      L"Absent Section",
    };
    int k;
    int before;

    if (!PathFileExistsLong(configFile)) {
      wprintf(L"SKIP reference configuration not found\n");
      return 77;
    }

    before = failures;
    for (k = 0; k < (int)(sizeof(keys) / sizeof(keys[0])); k++) {
      wchar_t fromApi[MAX_PATH_LONG];
      wchar_t fromEngine[MAX_PATH_LONG];
      DWORD lenApi, lenEngine;

      lenApi = GetPrivateProfileStringW(keys[k].section, keys[k].name, L"(def)",
                                        fromApi, MAX_PATH_LONG, configFile);
      lenEngine = IniFile_GetString(configFile, keys[k].section, keys[k].name,
                                    L"(def)", fromEngine, MAX_PATH_LONG);
      if (wcscmp(fromApi, fromEngine) != 0 || lenApi != lenEngine) {
        wprintf(L"FAIL equivalence [%ls] %ls: api=[%ls]/%lu engine=[%ls]/%lu\n",
                keys[k].section, keys[k].name, fromApi, lenApi,
                fromEngine, lenEngine);
        failures++;
      }
    }
    Expect(failures == before, L"key reads match the profile API");

    before = failures;
    for (k = 0; k < (int)(sizeof(sections) / sizeof(sections[0])); k++) {
      wchar_t fromApi[16384];
      wchar_t fromEngine[16384];
      DWORD lenApi, lenEngine;

      lenApi = GetPrivateProfileSectionW(sections[k], fromApi,
                                         sizeof(fromApi) / sizeof(fromApi[0]),
                                         configFile);
      lenEngine = IniFile_GetSection(configFile, sections[k], fromEngine,
                                     sizeof(fromEngine) / sizeof(fromEngine[0]));
      if (lenApi != lenEngine || memcmp(fromApi, fromEngine,
                                       (size_t)lenApi * sizeof(wchar_t)) != 0) {
        wprintf(L"FAIL section equivalence [%ls]: api=%lu engine=%lu\n",
                sections[k], lenApi, lenEngine);
        failures++;
      }
    }
    Expect(failures == before, L"section dumps match the profile API");
  }

  if (failures) {
    wprintf(L"%d failure(s)\n", failures);
    return 1;
  }
  wprintf(L"all ini file checks passed\n");
  return 0;
}
