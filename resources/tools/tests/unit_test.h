// Shared helpers for the small unit tests in this folder.
//
// Every function is inline so an unused helper does not trigger C4505 under
// /W4 /WX. Each test keeps its own counters and prints the failed labels.

#ifndef NP2_UNIT_TEST_H
#define NP2_UNIT_TEST_H

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include "PathHelper.h"

static int g_unit_checks = 0;
static int g_unit_failures = 0;

static __inline void Check(BOOL condition,const WCHAR *message)
{
  g_unit_checks++;
  if (condition) {
    wprintf(L"ok   %ls\n",message);
  }
  else {
    g_unit_failures++;
    wprintf(L"FAIL %ls\n",message);
  }
}

static __inline int UnitFinish(void)
{
  if (g_unit_failures > 0) {
    wprintf(L"%d failure(s) out of %d check(s)\n",g_unit_failures,g_unit_checks);
    return 1;
  }
  wprintf(L"all %d check(s) passed\n",g_unit_checks);
  return 0;
}

static __inline BOOL UnitWriteFile(const WCHAR *path,const void *data,DWORD size)
{
  HANDLE file;
  DWORD written = 0;
  BOOL ok;

  file = CreateFileW(path,GENERIC_WRITE,0,NULL,CREATE_ALWAYS,
                     FILE_ATTRIBUTE_NORMAL,NULL);
  if (file == INVALID_HANDLE_VALUE)
    return FALSE;

  ok = WriteFile(file,data,size,&written,NULL) && written == size;
  CloseHandle(file);
  return ok;
}

static __inline BOOL UnitReadFile(const WCHAR *path,void *buffer,DWORD capacity,
                                  DWORD *size)
{
  HANDLE file;
  DWORD length;
  DWORD read = 0;

  file = CreateFileW(path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,
                     NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
  if (file == INVALID_HANDLE_VALUE)
    return FALSE;

  length = GetFileSize(file,NULL);
  if (length == INVALID_FILE_SIZE || length > capacity) {
    CloseHandle(file);
    return FALSE;
  }

  if (!ReadFile(file,buffer,length,&read,NULL) || read != length) {
    CloseHandle(file);
    return FALSE;
  }
  CloseHandle(file);

  if (size != NULL)
    *size = length;
  return TRUE;
}

static __inline BOOL UnitFileEquals(const WCHAR *path,const void *data,DWORD size)
{
  BYTE buffer[4096];
  DWORD length = 0;

  if (size > sizeof(buffer))
    return FALSE;
  if (!UnitReadFile(path,buffer,sizeof(buffer),&length))
    return FALSE;
  return length == size && memcmp(buffer,data,size) == 0;
}

static __inline BOOL UnitFileExists(const WCHAR *path)
{
  return GetFileAttributesW(path) != INVALID_FILE_ATTRIBUTES;
}

static __inline BOOL UnitWriteUnicodeFile(const WCHAR *path,const WCHAR *text)
{
  size_t length = wcslen(text);
  size_t bytes = (length + 1) * sizeof(WCHAR);
  BYTE *buffer = (BYTE *)malloc(bytes);
  BOOL ok;

  if (buffer == NULL)
    return FALSE;
  ((WCHAR *)buffer)[0] = 0xFEFF;
  memcpy(buffer + sizeof(WCHAR),text,length * sizeof(WCHAR));
  ok = UnitWriteFile(path,buffer,(DWORD)bytes);
  free(buffer);
  return ok;
}

static __inline BOOL UnitReadUnicodeContains(const WCHAR *path,const WCHAR *needle)
{
  HANDLE file;
  DWORD length;
  DWORD read = 0;
  WCHAR *text;
  BOOL found;

  file = CreateFileW(path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,
                     NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
  if (file == INVALID_HANDLE_VALUE)
    return FALSE;

  length = GetFileSize(file,NULL);
  if (length == INVALID_FILE_SIZE || length < 2 || (length & 1) != 0) {
    CloseHandle(file);
    return FALSE;
  }

  text = (WCHAR *)malloc((size_t)length + sizeof(WCHAR));
  if (text == NULL) {
    CloseHandle(file);
    return FALSE;
  }

  if (!ReadFile(file,text,length,&read,NULL) || read != length) {
    free(text);
    CloseHandle(file);
    return FALSE;
  }
  CloseHandle(file);
  text[length / sizeof(WCHAR)] = L'\0';

  found = wcsstr(text,needle) != NULL;
  free(text);
  return found;
}

static __inline BOOL UnitCreateTempDir(WCHAR *folder,size_t count,const WCHAR *tag)
{
  WCHAR tempPath[MAX_PATH];

  if (GetTempPathW(_countof(tempPath),tempPath) == 0)
    return FALSE;

  swprintf_s(folder,count,L"%lsnotepad2-%ls-%lu-%lu",
             tempPath,tag,GetCurrentProcessId(),GetTickCount());
  return CreateDirectoryW(folder,NULL) != 0;
}

static __inline void UnitRemoveTree(const WCHAR *folder)
{
  WCHAR search[MAX_PATH_LONG];
  WCHAR child[MAX_PATH_LONG];
  WIN32_FIND_DATAW data;
  HANDLE find;

  swprintf_s(search,_countof(search),L"%ls\\*",folder);
  find = FindFirstFileW(search,&data);
  if (find != INVALID_HANDLE_VALUE) {
    do {
      if (lstrcmpW(data.cFileName,L".") == 0 ||
          lstrcmpW(data.cFileName,L"..") == 0)
        continue;
      swprintf_s(child,_countof(child),L"%ls\\%ls",folder,data.cFileName);
      if (data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
        if (!(data.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT))
          UnitRemoveTree(child);
      }
      else {
        SetFileAttributesW(child,FILE_ATTRIBUTE_NORMAL);
        DeleteFileW(child);
      }
    } while (FindNextFileW(find,&data));
    FindClose(find);
  }
  RemoveDirectoryW(folder);
}

static __inline BOOL UnitWriteBytes(const WCHAR *path,const void *data,DWORD size)
{
  return UnitWriteFile(path,data,size);
}

static __inline void UnitBuildDeepPath(const WCHAR *base,WCHAR *deep,size_t count,
                                       int segments)
{
  int i;

  wcscpy_s(deep,count,base);
  for (i = 0; i < segments; i++)
    wcscat_s(deep,count,L"\\abcdefghijklmnopqrstuvwxyz012345");
}

#endif
