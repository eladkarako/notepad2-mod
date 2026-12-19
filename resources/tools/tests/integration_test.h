// Shared helpers for integration tests that drive the built application.
//
// Every function is inline so an unused helper does not trigger C4505 under
// /W4 /WX. The tests include this header after defining WIN32_LEAN_AND_MEAN.

#ifndef NP2_INTEGRATION_TEST_H
#define NP2_INTEGRATION_TEST_H

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include "PathHelper.h"
#include "scintilla.h"

#pragma comment(lib, "user32.lib")

#define IT_EXIT_SKIP 77
#define IT_TIMEOUT_MS 8000
#define IT_APP_CLASS L"Notepad2U"
#define IT_DIALOG_CLASS L"#32770"

static int g_it_checks = 0;
static int g_it_failures = 0;

static __inline BOOL Expect(BOOL condition,const WCHAR *message)
{
  g_it_checks++;
  if (condition) {
    wprintf(L"ok   %ls\n",message);
    return TRUE;
  }
  g_it_failures++;
  wprintf(L"FAIL %ls\n",message);
  return FALSE;
}

static __inline int ItFinish(void)
{
  if (g_it_failures > 0) {
    wprintf(L"%d failure(s) out of %d check(s)\n",g_it_failures,g_it_checks);
    return 1;
  }
  wprintf(L"all %d check(s) passed\n",g_it_checks);
  return 0;
}

static __inline BOOL ItFindApplicationPath(WCHAR *buffer,size_t count)
{
  DWORD length = GetEnvironmentVariableW(L"NP2_TEST_EXE",buffer,(DWORD)count);
  if (length > 0 && length < count &&
      GetFileAttributesW(buffer) != INVALID_FILE_ATTRIBUTES)
    return TRUE;

  wcscpy_s(buffer,count,L"bin\\x64\\Release\\notepad2.exe");
  if (GetFileAttributesW(buffer) != INVALID_FILE_ATTRIBUTES)
    return TRUE;

  wcscpy_s(buffer,count,L"bin\\x64\\Debug\\notepad2.exe");
  return GetFileAttributesW(buffer) != INVALID_FILE_ATTRIBUTES;
}

static __inline BOOL ItCreateTempFolder(WCHAR *folder,size_t count,const WCHAR *tag)
{
  WCHAR tempPath[MAX_PATH];

  if (GetTempPathW(_countof(tempPath),tempPath) == 0)
    return FALSE;

  swprintf_s(folder,count,L"%lsnotepad2-%ls-%lu-%lu",
             tempPath,tag,GetCurrentProcessId(),GetTickCount());
  return CreateDirectoryW(folder,NULL) != 0;
}

static __inline void ItRemoveTree(const WCHAR *folder)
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
          ItRemoveTree(child);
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

static __inline BOOL ItWriteFile(const WCHAR *path,const void *data,DWORD size)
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

static __inline BOOL ItWriteText(const WCHAR *path,const char *text)
{
  return ItWriteFile(path,text,(DWORD)strlen(text));
}

static __inline BOOL ItWriteUnicodeFile(const WCHAR *path,const WCHAR *text)
{
  size_t length = wcslen(text);
  size_t bytes = (length + 1) * sizeof(WCHAR);
  BYTE *buffer = (BYTE *)malloc(bytes);
  BOOL ok;

  if (buffer == NULL)
    return FALSE;
  ((WCHAR *)buffer)[0] = 0xFEFF;
  memcpy(buffer + sizeof(WCHAR),text,length * sizeof(WCHAR));
  ok = ItWriteFile(path,buffer,(DWORD)bytes);
  free(buffer);
  return ok;
}

static __inline BOOL ItReadFile(const WCHAR *path,void *buffer,DWORD capacity,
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

static __inline BOOL ItFileEquals(const WCHAR *path,const void *data,DWORD size)
{
  BYTE buffer[65536];
  DWORD length = 0;

  if (size > sizeof(buffer))
    return FALSE;
  if (!ItReadFile(path,buffer,sizeof(buffer),&length))
    return FALSE;
  return length == size && memcmp(buffer,data,size) == 0;
}

static __inline BOOL ItFileExists(const WCHAR *path)
{
  return GetFileAttributesW(path) != INVALID_FILE_ATTRIBUTES;
}

static __inline BOOL ItFileContains(const WCHAR *path,const char *needle)
{
  HANDLE file;
  DWORD length;
  DWORD read = 0;
  char *text;
  BOOL found;

  file = CreateFileW(path,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,
                     NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
  if (file == INVALID_HANDLE_VALUE)
    return FALSE;

  length = GetFileSize(file,NULL);
  if (length == INVALID_FILE_SIZE) {
    CloseHandle(file);
    return FALSE;
  }

  text = (char *)malloc((size_t)length + 1);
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
  text[length] = '\0';

  found = strstr(text,needle) != NULL;
  free(text);
  return found;
}

static __inline BOOL ItWideFileContains(const WCHAR *path,const WCHAR *needle)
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

static __inline BOOL ItWaitForFile(const WCHAR *path)
{
  DWORD waited = 0;

  for (;;) {
    if (ItFileExists(path))
      return TRUE;
    if (waited >= IT_TIMEOUT_MS)
      return FALSE;
    Sleep(50);
    waited += 50;
  }
}

static __inline BOOL ItWaitForFileContains(const WCHAR *path,const char *needle)
{
  DWORD waited = 0;

  for (;;) {
    if (ItFileContains(path,needle))
      return TRUE;
    if (waited >= IT_TIMEOUT_MS)
      return FALSE;
    Sleep(50);
    waited += 50;
  }
}

static __inline BOOL ItWaitForWideFileContains(const WCHAR *path,const WCHAR *needle)
{
  DWORD waited = 0;

  for (;;) {
    if (ItWideFileContains(path,needle))
      return TRUE;
    if (waited >= IT_TIMEOUT_MS)
      return FALSE;
    Sleep(50);
    waited += 50;
  }
}

typedef struct {
  DWORD pid;
  HWND hwnd;
  BOOL dialog;
} ItWindowSearch;

static __inline BOOL CALLBACK ItFindWindowProc(HWND hwnd,LPARAM lParam)
{
  ItWindowSearch *search = (ItWindowSearch *)lParam;
  DWORD pid = 0;
  WCHAR className[64];

  GetWindowThreadProcessId(hwnd,&pid);
  if (pid != search->pid || !IsWindowVisible(hwnd))
    return TRUE;
  if (!search->dialog && GetWindow(hwnd,GW_OWNER) != NULL)
    return TRUE;

  className[0] = L'\0';
  GetClassNameW(hwnd,className,_countof(className));
  if (lstrcmpW(className,search->dialog ? IT_DIALOG_CLASS : IT_APP_CLASS) != 0)
    return TRUE;

  search->hwnd = hwnd;
  return FALSE;
}

static __inline HWND ItFindWindowForProcess(DWORD pid,BOOL dialog)
{
  ItWindowSearch search;
  search.pid = pid;
  search.hwnd = NULL;
  search.dialog = dialog;
  EnumWindows(ItFindWindowProc,(LPARAM)&search);
  return search.hwnd;
}

static __inline BOOL ItWaitForWindow(DWORD pid,BOOL dialog,HWND *out)
{
  DWORD waited = 0;

  for (;;) {
    HWND hwnd = ItFindWindowForProcess(pid,dialog);
    if (hwnd != NULL) {
      *out = hwnd;
      return TRUE;
    }
    if (waited >= IT_TIMEOUT_MS)
      return FALSE;
    Sleep(100);
    waited += 100;
  }
}

static __inline BOOL ItWaitForClose(HWND hwnd)
{
  DWORD waited = 0;

  while (IsWindow(hwnd)) {
    if (waited >= IT_TIMEOUT_MS)
      return FALSE;
    Sleep(50);
    waited += 50;
  }
  return TRUE;
}

static __inline BOOL ItWaitForTitleState(HWND hwnd,const WCHAR *text,BOOL modified)
{
  DWORD waited = 0;
  WCHAR title[512];

  for (;;) {
    title[0] = L'\0';
    GetWindowTextW(hwnd,title,_countof(title));
    if (wcsstr(title,text) != NULL && (title[0] == L'*') == modified)
      return TRUE;
    if (waited >= IT_TIMEOUT_MS)
      return FALSE;
    Sleep(50);
    waited += 50;
  }
}

static __inline BOOL ItWaitForTitle(HWND hwnd,const WCHAR *text)
{
  DWORD waited = 0;
  WCHAR title[512];

  for (;;) {
    title[0] = L'\0';
    GetWindowTextW(hwnd,title,_countof(title));
    if (wcsstr(title,text) != NULL)
      return TRUE;
    if (waited >= IT_TIMEOUT_MS)
      return FALSE;
    Sleep(50);
    waited += 50;
  }
}

static __inline BOOL ItStartApplication(const WCHAR *folder,
                                        const WCHAR *executable,
                                        const WCHAR *arguments,
                                        PROCESS_INFORMATION *process,
                                        HWND *main)
{
  WCHAR commandLine[MAX_PATH_LONG];
  STARTUPINFOW startup;

  swprintf_s(commandLine,_countof(commandLine),L"\"%ls\" %ls",
             executable,arguments);
  ZeroMemory(&startup,sizeof(startup));
  ZeroMemory(process,sizeof(*process));
  startup.cb = sizeof(startup);

  if (!CreateProcessW(executable,commandLine,NULL,NULL,FALSE,0,NULL,
                      folder,&startup,process))
    return FALSE;

  WaitForInputIdle(process->hProcess,5000);
  if (!ItWaitForWindow(process->dwProcessId,FALSE,main)) {
    TerminateProcess(process->hProcess,1);
    WaitForSingleObject(process->hProcess,5000);
    CloseHandle(process->hThread);
    CloseHandle(process->hProcess);
    return FALSE;
  }
  return TRUE;
}

static __inline BOOL ItCloseApplication(PROCESS_INFORMATION *process,HWND main)
{
  DWORD exitCode = 0;
  BOOL ok = TRUE;

  if (main != NULL)
    PostMessageW(main,WM_CLOSE,0,0);

  if (WaitForSingleObject(process->hProcess,IT_TIMEOUT_MS) != WAIT_OBJECT_0) {
    TerminateProcess(process->hProcess,1);
    WaitForSingleObject(process->hProcess,5000);
    ok = FALSE;
  }
  else {
    GetExitCodeProcess(process->hProcess,&exitCode);
    if (exitCode != 0)
      ok = FALSE;
  }

  CloseHandle(process->hThread);
  CloseHandle(process->hProcess);
  return ok;
}

static __inline HWND ItFindEditor(HWND main)
{
  return FindWindowExW(main,NULL,L"Scintilla",NULL);
}

static __inline int ItEditorText(HWND editor,char *buffer,int capacity)
{
  if (capacity <= 0)
    return 0;
  buffer[0] = '\0';
  return (int)SendMessageW(editor,SCI_GETTEXT,(WPARAM)capacity,(LPARAM)buffer);
}

static __inline BOOL ItEditorTextContains(HWND editor,const char *needle)
{
  int length = (int)SendMessageW(editor,SCI_GETLENGTH,0,0);
  char *buffer = (char *)malloc((size_t)length + 1);
  BOOL found;

  if (buffer == NULL)
    return FALSE;
  ItEditorText(editor,buffer,length + 1);
  found = strstr(buffer,needle) != NULL;
  free(buffer);
  return found;
}

static __inline BOOL ItWaitForEditorText(HWND editor,const char *needle)
{
  DWORD waited = 0;

  for (;;) {
    if (ItEditorTextContains(editor,needle))
      return TRUE;
    if (waited >= IT_TIMEOUT_MS)
      return FALSE;
    Sleep(50);
    waited += 50;
  }
}

static __inline void ItSetEditorText(HWND editor,const char *text)
{
  SendMessageW(editor,SCI_SETTEXT,0,(LPARAM)text);
}

static __inline void ItSelectAll(HWND editor)
{
  SendMessageW(editor,SCI_SELECTALL,0,0);
}

static __inline int ItEditorLine(HWND editor)
{
  int position = (int)SendMessageW(editor,SCI_GETCURRENTPOS,0,0);
  return (int)SendMessageW(editor,SCI_LINEFROMPOSITION,(WPARAM)position,0);
}

static __inline int ItEditorColumn(HWND editor)
{
  int position = (int)SendMessageW(editor,SCI_GETCURRENTPOS,0,0);
  int line = (int)SendMessageW(editor,SCI_LINEFROMPOSITION,(WPARAM)position,0);
  int start = (int)SendMessageW(editor,SCI_POSITIONFROMLINE,(WPARAM)line,0);
  return position - start;
}

static __inline BOOL ItPostCommand(HWND main,UINT command)
{
  return PostMessageW(main,WM_COMMAND,(WPARAM)command,0) != 0;
}

static __inline BOOL ItSendCommand(HWND main,UINT command)
{
  return SendMessageTimeoutW(main,WM_COMMAND,(WPARAM)command,0,
                             SMTO_ABORTIFHUNG,IT_TIMEOUT_MS,NULL) != 0;
}

static __inline UINT ItFindMenuCommand(HMENU menu,UINT command)
{
  int count;
  int i;
  UINT result = 0xFFFFFFFF;

  if (menu == NULL)
    return result;
  count = GetMenuItemCount(menu);
  for (i = 0; i < count; i++) {
    UINT id = GetMenuItemID(menu,i);
    if (id == command)
      return GetMenuState(menu,command,MF_BYCOMMAND);
    if (id == (UINT)-1) {
      HMENU sub = GetSubMenu(menu,i);
      if (sub != NULL) {
        result = ItFindMenuCommand(sub,command);
        if (result != 0xFFFFFFFF)
          return result;
      }
    }
  }
  return result;
}

static __inline UINT ItMenuCommandState(HWND main,UINT command)
{
  return ItFindMenuCommand(GetMenu(main),command);
}

static __inline BOOL ItWaitForMenuChecked(HWND main,UINT command,BOOL checked)
{
  DWORD waited = 0;

  for (;;) {
    UINT state = ItMenuCommandState(main,command);
    if (state != 0xFFFFFFFF &&
        (((state & MF_CHECKED) != 0) == checked))
      return TRUE;
    if (waited >= IT_TIMEOUT_MS)
      return FALSE;
    Sleep(50);
    waited += 50;
  }
}

#endif
