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
#pragma comment(lib, "gdi32.lib")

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

  wcscpy_s(buffer,count,L"bin\\x64\\Release\\notepad2_x64.exe");
  if (GetFileAttributesW(buffer) != INVALID_FILE_ATTRIBUTES)
    return TRUE;

  wcscpy_s(buffer,count,L"bin\\x64\\Debug\\notepad2_x64.exe");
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

static __inline BOOL ItWriteUtf8File(const WCHAR *path,const WCHAR *text,BOOL bom)
{
  int bytes = WideCharToMultiByte(CP_UTF8,0,text,-1,NULL,0,NULL,NULL);
  BYTE *buffer;
  BOOL ok;

  if (bytes <= 0)
    return FALSE;
  buffer = (BYTE *)malloc((size_t)bytes + (bom ? 3 : 0));
  if (buffer == NULL)
    return FALSE;
  if (bom) {
    buffer[0] = 0xEF;
    buffer[1] = 0xBB;
    buffer[2] = 0xBF;
  }
  WideCharToMultiByte(CP_UTF8,0,text,-1,
                      (char *)buffer + (bom ? 3 : 0),bytes,NULL,NULL);
  ok = ItWriteFile(path,buffer,(DWORD)bytes - 1 + (bom ? 3 : 0));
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

static __inline BOOL ItWaitForFileEquals(const WCHAR *path,const void *data,DWORD size)
{
  DWORD waited = 0;

  for (;;) {
    if (ItFileEquals(path,data,size))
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

static __inline BOOL ItWaitForTitleNotContains(HWND hwnd,const WCHAR *text)
{
  DWORD waited = 0;
  WCHAR title[512];

  for (;;) {
    title[0] = L'\0';
    GetWindowTextW(hwnd,title,_countof(title));
    if (wcsstr(title,text) == NULL)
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

// Closes the application and answers "No" to a pending save-changes prompt so
// tests can finish after modifying the document without writing to disk.
static __inline BOOL ItCloseApplicationDiscard(PROCESS_INFORMATION *process,
                                               HWND main)
{
  DWORD waited = 0;
  DWORD exitCode = 0;
  BOOL ok = TRUE;

  if (main != NULL)
    PostMessageW(main,WM_CLOSE,0,0);

  for (;;) {
    if (WaitForSingleObject(process->hProcess,0) == WAIT_OBJECT_0)
      break;
    {
      HWND dialog = ItFindWindowForProcess(process->dwProcessId,TRUE);
      if (dialog != NULL)
        PostMessageW(dialog,WM_COMMAND,IDNO,0);
    }
    if (waited >= IT_TIMEOUT_MS) {
      TerminateProcess(process->hProcess,1);
      WaitForSingleObject(process->hProcess,5000);
      ok = FALSE;
      break;
    }
    Sleep(50);
    waited += 50;
  }

  if (ok) {
    GetExitCodeProcess(process->hProcess,&exitCode);
    if (exitCode != 0)
      ok = FALSE;
  }

  CloseHandle(process->hThread);
  CloseHandle(process->hProcess);
  return ok;
}

static __inline BOOL ItCopyApplication(const WCHAR *source,const WCHAR *folder,
                                       WCHAR *target,size_t count)
{
  swprintf_s(target,count,L"%ls\\notepad2.exe",folder);
  return CopyFileW(source,target,FALSE) != 0;
}

static __inline HWND ItFindEditor(HWND main);

static __inline BOOL ItStartTestApplication(const WCHAR *folder,
                                            const WCHAR *executable,
                                            const WCHAR *arguments,
                                            PROCESS_INFORMATION *process,
                                            HWND *main,HWND *editor)
{
  if (!ItStartApplication(folder,executable,arguments,process,main))
    return FALSE;
  *editor = ItFindEditor(*main);
  if (*editor == NULL) {
    ItCloseApplication(process,*main);
    return FALSE;
  }
  return TRUE;
}

static __inline HWND ItFindEditor(HWND main)
{
  return FindWindowExW(main,NULL,L"Scintilla",NULL);
}

// Scintilla's SCI_* messages are not marshaled across processes, so text is
// read through WM_GETTEXT, which USER32 marshals for another process's window.
static __inline int ItEditorText(HWND editor,char *buffer,int capacity)
{
  int wideLength;
  WCHAR *wide;
  int bytes;
  char *utf8;

  if (capacity <= 0)
    return 0;
  buffer[0] = '\0';
  wideLength = (int)SendMessageW(editor,WM_GETTEXTLENGTH,0,0);
  if (wideLength < 0)
    wideLength = 0;
  wide = (WCHAR *)malloc(((size_t)wideLength + 1) * sizeof(WCHAR));
  if (wide == NULL)
    return 0;
  wide[0] = L'\0';
  SendMessageW(editor,WM_GETTEXT,(WPARAM)(wideLength + 1),(LPARAM)wide);

  bytes = WideCharToMultiByte(CP_UTF8,0,wide,-1,NULL,0,NULL,NULL);
  if (bytes <= 0) {
    free(wide);
    return 0;
  }
  utf8 = (char *)malloc((size_t)bytes);
  if (utf8 == NULL) {
    free(wide);
    return 0;
  }
  WideCharToMultiByte(CP_UTF8,0,wide,-1,utf8,bytes,NULL,NULL);
  strncpy_s(buffer,(size_t)capacity,utf8,_TRUNCATE);
  bytes = (int)strlen(buffer);
  free(utf8);
  free(wide);
  return bytes;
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

static __inline BOOL ItEditorTextEquals(HWND editor,const char *expected)
{
  int length = (int)SendMessageW(editor,SCI_GETLENGTH,0,0);
  char *buffer = (char *)malloc((size_t)length + 1);
  BOOL equal = FALSE;

  if (buffer == NULL)
    return FALSE;
  ItEditorText(editor,buffer,length + 1);
  equal = strcmp(buffer,expected) == 0;
  free(buffer);
  return equal;
}

static __inline BOOL ItWaitForEditorTextEquals(HWND editor,const char *expected)
{
  DWORD waited = 0;

  for (;;) {
    if (ItEditorTextEquals(editor,expected))
      return TRUE;
    if (waited >= IT_TIMEOUT_MS)
      return FALSE;
    Sleep(50);
    waited += 50;
  }
}

static __inline BOOL ItEditorTextContainsW(HWND editor,const WCHAR *needle)
{
  int bytes = WideCharToMultiByte(CP_UTF8,0,needle,-1,NULL,0,NULL,NULL);
  char *utf8;
  BOOL found;

  if (bytes <= 0)
    return FALSE;
  utf8 = (char *)malloc((size_t)bytes);
  if (utf8 == NULL)
    return FALSE;
  WideCharToMultiByte(CP_UTF8,0,needle,-1,utf8,bytes,NULL,NULL);
  found = ItEditorTextContains(editor,utf8);
  free(utf8);
  return found;
}

static __inline BOOL ItWaitForEditorTextContainsW(HWND editor,const WCHAR *needle)
{
  DWORD waited = 0;

  for (;;) {
    if (ItEditorTextContainsW(editor,needle))
      return TRUE;
    if (waited >= IT_TIMEOUT_MS)
      return FALSE;
    Sleep(50);
    waited += 50;
  }
}

static __inline int ItEditorLength(HWND editor)
{
  return (int)SendMessageW(editor,SCI_GETLENGTH,0,0);
}

static __inline int ItEditorCodepage(HWND editor)
{
  return (int)SendMessageW(editor,SCI_GETCODEPAGE,0,0);
}

static __inline int ItEditorEolMode(HWND editor)
{
  return (int)SendMessageW(editor,SCI_GETEOLMODE,0,0);
}

static __inline BOOL ItSetClipboardText(const WCHAR *text);
static __inline void ItSelectAll(HWND editor);

static __inline void ItEditorSetSelection(HWND editor,int start,int end)
{
  SendMessageW(editor,SCI_SETSEL,(WPARAM)start,(LPARAM)end);
}

static __inline int ItEditorSelectionStart(HWND editor)
{
  return (int)SendMessageW(editor,SCI_GETSELECTIONSTART,0,0);
}

static __inline int ItEditorSelectionEnd(HWND editor)
{
  return (int)SendMessageW(editor,SCI_GETSELECTIONEND,0,0);
}

static __inline void ItEditorSetCaret(HWND editor,int position)
{
  SendMessageW(editor,SCI_GOTOPOS,(WPARAM)position,0);
}

static __inline void ItEditorSendText(HWND editor,const char *text)
{
  while (*text != '\0') {
    SendMessageW(editor,WM_CHAR,(WPARAM)(unsigned char)*text,1);
    text++;
  }
}

static __inline void ItEditorSendTextW(HWND editor,const WCHAR *text)
{
  while (*text != L'\0') {
    SendMessageW(editor,WM_CHAR,(WPARAM)*text,1);
    text++;
  }
}

static __inline BOOL ItEditorHasLayoutRTL(HWND editor)
{
  return (GetWindowLongPtrW(editor,GWL_EXSTYLE) & WS_EX_LAYOUTRTL) != 0;
}

static __inline BOOL ItWaitForEditorLayoutRTL(HWND editor,BOOL enabled)
{
  DWORD waited = 0;

  for (;;) {
    if (ItEditorHasLayoutRTL(editor) == (enabled != FALSE))
      return TRUE;
    if (waited >= IT_TIMEOUT_MS)
      return FALSE;
    Sleep(50);
    waited += 50;
  }
}

static __inline void ItFocusEditor(HWND main,HWND editor)
{
  DWORD foregroundThread = GetWindowThreadProcessId(GetForegroundWindow(),NULL);
  DWORD targetThread = GetWindowThreadProcessId(main,NULL);
  DWORD currentThread = GetCurrentThreadId();

  if (foregroundThread != 0)
    AttachThreadInput(currentThread,foregroundThread,TRUE);
  if (targetThread != 0)
    AttachThreadInput(currentThread,targetThread,TRUE);

  ShowWindow(main,SW_RESTORE);
  BringWindowToTop(main);
  SetForegroundWindow(main);
  SetFocus(editor);

  if (targetThread != 0)
    AttachThreadInput(currentThread,targetThread,FALSE);
  if (foregroundThread != 0)
    AttachThreadInput(currentThread,foregroundThread,FALSE);
}

// Sends Ctrl + left/right Shift to the focused editor. The RTL shortcut is
// handled in the message loop, so a real keyboard event is required for
// GetKeyState(VK_CONTROL) to report the modifier as held.
static __inline void ItSendRTLShortcut(HWND main,HWND editor,BOOL rightShift,
                                       BOOL rightCtrl)
{
  BYTE shiftScan = (BYTE)(rightShift ? 0x36 : 0x2A);
  BYTE ctrlVk = (BYTE)(rightCtrl ? VK_RCONTROL : VK_CONTROL);

  ItFocusEditor(main,editor);
  Sleep(80);
  keybd_event(ctrlVk,0x1D,0,0);
  Sleep(50);
  keybd_event(VK_SHIFT,shiftScan,0,0);
  Sleep(80);
  keybd_event(VK_SHIFT,shiftScan,KEYEVENTF_KEYUP,0);
  keybd_event(ctrlVk,0x1D,KEYEVENTF_KEYUP,0);
  Sleep(180);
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

// SCI_SETTEXT also takes a pointer and cannot cross a process boundary, so the
// text is placed on the clipboard and pasted instead.
static __inline void ItSetEditorText(HWND editor,const char *text)
{
  UINT codePage = CP_UTF8;
  int length = MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,text,-1,NULL,0);
  WCHAR *wide;

  if (length <= 0) {
    codePage = CP_ACP;
    length = MultiByteToWideChar(CP_ACP,0,text,-1,NULL,0);
  }
  if (length <= 0)
    return;
  wide = (WCHAR *)malloc((size_t)length * sizeof(WCHAR));
  if (wide == NULL)
    return;
  MultiByteToWideChar(codePage,0,text,-1,wide,length);
  if (ItSetClipboardText(wide)) {
    ItSelectAll(editor);
    SendMessageW(editor,WM_PASTE,0,0);
  }
  free(wide);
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

// Copies the executable into a fresh temporary folder and optionally writes an
// implicit notepad2.ini next to it. Call ItRemoveTree(folder) when finished.
static __inline BOOL ItCreateTestApplication(WCHAR *folder,size_t folderCount,
                                             WCHAR *executable,size_t executableCount,
                                             const WCHAR *tag,const char *iniContent)
{
  WCHAR application[MAX_PATH];
  WCHAR iniFile[MAX_PATH_LONG];

  if (!ItFindApplicationPath(application,_countof(application)))
    return FALSE;
  if (!ItCreateTempFolder(folder,folderCount,tag))
    return FALSE;
  if (!ItCopyApplication(application,folder,executable,executableCount)) {
    ItRemoveTree(folder);
    return FALSE;
  }
  if (iniContent != NULL) {
    swprintf_s(iniFile,_countof(iniFile),L"%ls\\notepad2.ini",folder);
    if (!ItWriteText(iniFile,iniContent)) {
      ItRemoveTree(folder);
      return FALSE;
    }
  }
  return TRUE;
}

static __inline BOOL ItWaitForDialog(DWORD pid,HWND *dialog)
{
  return ItWaitForWindow(pid,TRUE,dialog);
}

static __inline BOOL ItCloseDialog(HWND dialog,WPARAM command)
{
  DWORD waited = 0;

  if (!PostMessageW(dialog,WM_COMMAND,command,0))
    return FALSE;

  for (;;) {
    if (!IsWindow(dialog))
      return TRUE;
    // Standard message boxes occasionally ignore a bare WM_COMMAND; click
    // the matching button directly as a fallback before giving up.
    if (waited == 400) {
      HWND button = GetDlgItem(dialog,(int)command);
      if (button != NULL)
        PostMessageW(button,BM_CLICK,0,0);
    }
    if (waited == 900)
      PostMessageW(dialog,WM_CLOSE,0,0);
    if (waited >= IT_TIMEOUT_MS)
      return FALSE;
    Sleep(50);
    waited += 50;
  }
}

typedef struct {
  const WCHAR *needle;
  BOOL found;
} ItDialogTextSearch;

static __inline BOOL CALLBACK ItDialogTextProc(HWND hwnd,LPARAM lParam)
{
  ItDialogTextSearch *search = (ItDialogTextSearch *)lParam;
  WCHAR text[1024];

  text[0] = L'\0';
  GetWindowTextW(hwnd,text,_countof(text));
  if (wcsstr(text,search->needle) != NULL) {
    search->found = TRUE;
    return FALSE;
  }
  return TRUE;
}

static __inline BOOL ItDialogContainsText(HWND dialog,const WCHAR *needle)
{
  WCHAR title[512];
  ItDialogTextSearch search;

  title[0] = L'\0';
  GetWindowTextW(dialog,title,_countof(title));
  if (wcsstr(title,needle) != NULL)
    return TRUE;

  search.needle = needle;
  search.found = FALSE;
  EnumChildWindows(dialog,ItDialogTextProc,(LPARAM)&search);
  return search.found;
}

static __inline BOOL ItWaitForDialogText(HWND dialog,const WCHAR *needle)
{
  DWORD waited = 0;

  for (;;) {
    if (ItDialogContainsText(dialog,needle))
      return TRUE;
    if (waited >= IT_TIMEOUT_MS)
      return FALSE;
    Sleep(50);
    waited += 50;
  }
}

static __inline BOOL ItSetDialogItemText(HWND dialog,int control,const WCHAR *text)
{
  HWND item = GetDlgItem(dialog,control);
  if (item == NULL)
    return FALSE;
  return SendMessageW(item,WM_SETTEXT,0,(LPARAM)text) != 0;
}

static __inline BOOL ItGetDialogItemText(HWND dialog,int control,WCHAR *buffer,int count)
{
  HWND item = GetDlgItem(dialog,control);
  if (item == NULL || count <= 0)
    return FALSE;
  buffer[0] = L'\0';
  return SendMessageW(item,WM_GETTEXT,(WPARAM)count,(LPARAM)buffer) > 0;
}

static __inline void ItSetDialogCheck(HWND dialog,int control,BOOL checked)
{
  HWND item = GetDlgItem(dialog,control);
  if (item != NULL)
    SendMessageW(item,BM_SETCHECK,checked ? BST_CHECKED : BST_UNCHECKED,0);
}

static __inline BOOL ItIsDialogChecked(HWND dialog,int control)
{
  HWND item = GetDlgItem(dialog,control);
  if (item == NULL)
    return FALSE;
  return SendMessageW(item,BM_GETCHECK,0,0) == BST_CHECKED;
}

static __inline BOOL ItClickDialogControl(HWND dialog,int control)
{
  HWND item = GetDlgItem(dialog,control);
  if (item == NULL)
    return FALSE;
  SendMessageW(item,BM_CLICK,0,0);
  return TRUE;
}

static __inline BOOL ItSetClipboardText(const WCHAR *text)
{
  size_t bytes = (wcslen(text) + 1) * sizeof(WCHAR);
  HGLOBAL memory;
  void *target;
  int attempt;

  for (attempt = 0; attempt < 50; attempt++) {
    if (OpenClipboard(NULL))
      break;
    Sleep(20);
  }
  if (attempt == 50)
    return FALSE;

  EmptyClipboard();
  memory = GlobalAlloc(GMEM_MOVEABLE,bytes);
  if (memory == NULL) {
    CloseClipboard();
    return FALSE;
  }
  target = GlobalLock(memory);
  if (target == NULL) {
    GlobalFree(memory);
    CloseClipboard();
    return FALSE;
  }
  memcpy(target,text,bytes);
  GlobalUnlock(memory);
  if (SetClipboardData(CF_UNICODETEXT,memory) == NULL) {
    GlobalFree(memory);
    CloseClipboard();
    return FALSE;
  }
  CloseClipboard();
  return TRUE;
}

static __inline BOOL ItGetClipboardText(WCHAR *buffer,size_t count)
{
  HANDLE data;
  const WCHAR *source;
  int attempt;

  if (count == 0)
    return FALSE;
  buffer[0] = L'\0';

  for (attempt = 0; attempt < 50; attempt++) {
    if (OpenClipboard(NULL))
      break;
    Sleep(20);
  }
  if (attempt == 50)
    return FALSE;

  data = GetClipboardData(CF_UNICODETEXT);
  if (data == NULL) {
    CloseClipboard();
    return FALSE;
  }
  source = (const WCHAR *)GlobalLock(data);
  if (source == NULL) {
    CloseClipboard();
    return FALSE;
  }
  wcsncpy_s(buffer,count,source,_TRUNCATE);
  GlobalUnlock(data);
  CloseClipboard();
  return TRUE;
}

static __inline void ItClearClipboard(void)
{
  int attempt;

  for (attempt = 0; attempt < 50; attempt++) {
    if (OpenClipboard(NULL))
      break;
    Sleep(20);
  }
  if (attempt == 50)
    return;
  EmptyClipboard();
  CloseClipboard();
}

static __inline BOOL ItEditorTextEqualsW(HWND editor,const WCHAR *expected)
{
  int length = (int)SendMessageW(editor,WM_GETTEXTLENGTH,0,0);
  WCHAR *buffer;
  BOOL equal;

  if (length < 0)
    return FALSE;
  buffer = (WCHAR *)malloc(((size_t)length + 1) * sizeof(WCHAR));
  if (buffer == NULL)
    return FALSE;
  buffer[0] = L'\0';
  SendMessageW(editor,WM_GETTEXT,(WPARAM)(length + 1),(LPARAM)buffer);
  equal = wcscmp(buffer,expected) == 0;
  free(buffer);
  return equal;
}

static __inline BOOL ItWaitForEditorTextEqualsW(HWND editor,const WCHAR *expected)
{
  DWORD waited = 0;

  for (;;) {
    if (ItEditorTextEqualsW(editor,expected))
      return TRUE;
    if (waited >= IT_TIMEOUT_MS)
      return FALSE;
    Sleep(50);
    waited += 50;
  }
}

static __inline int ItEditorZoom(HWND editor)
{
  return (int)SendMessageW(editor,SCI_GETZOOM,0,0);
}

static __inline int ItEditorWrapMode(HWND editor)
{
  return (int)SendMessageW(editor,SCI_GETWRAPMODE,0,0);
}

static __inline int ItEditorUseTabs(HWND editor)
{
  return (int)SendMessageW(editor,SCI_GETUSETABS,0,0);
}

static __inline BOOL ItWaitForEditorCodepage(HWND editor,int codepage)
{
  DWORD waited = 0;

  for (;;) {
    if (ItEditorCodepage(editor) == codepage)
      return TRUE;
    if (waited >= IT_TIMEOUT_MS)
      return FALSE;
    Sleep(50);
    waited += 50;
  }
}

static __inline BOOL ItWaitForEditorEolMode(HWND editor,int mode)
{
  DWORD waited = 0;

  for (;;) {
    if (ItEditorEolMode(editor) == mode)
      return TRUE;
    if (waited >= IT_TIMEOUT_MS)
      return FALSE;
    Sleep(50);
    waited += 50;
  }
}

static __inline BOOL ItWaitForEditorZoom(HWND editor,int zoom)
{
  DWORD waited = 0;

  for (;;) {
    if (ItEditorZoom(editor) == zoom)
      return TRUE;
    if (waited >= IT_TIMEOUT_MS)
      return FALSE;
    Sleep(50);
    waited += 50;
  }
}

#endif
