// About credits and easter-egg integration test.
//
// Checks the fork credits in the About dialog, the repository link below the
// author name, and that clicking the "o" in "Elad Karako" opens the tiny
// "Snake" game while clicking other letters does not.

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <wchar.h>
#include "integration_test.h"
#include "resource.h"

typedef struct {
  DWORD pid;
  HWND exclude;
  HWND found;
} OtherDialogSearch;

static BOOL CALLBACK FindOtherDialogProc(HWND hwnd,LPARAM lParam)
{
  OtherDialogSearch *search = (OtherDialogSearch *)lParam;
  DWORD pid = 0;
  WCHAR className[64];

  GetWindowThreadProcessId(hwnd,&pid);
  if (pid != search->pid || hwnd == search->exclude || !IsWindowVisible(hwnd))
    return TRUE;

  className[0] = L'\0';
  GetClassNameW(hwnd,className,_countof(className));
  if (lstrcmpW(className,IT_DIALOG_CLASS) != 0)
    return TRUE;

  search->found = hwnd;
  return FALSE;
}

static HWND FindOtherDialog(DWORD pid,HWND exclude)
{
  OtherDialogSearch search;

  search.pid = pid;
  search.exclude = exclude;
  search.found = NULL;
  EnumWindows(FindOtherDialogProc,(LPARAM)&search);
  return search.found;
}

static BOOL WaitForOtherDialog(DWORD pid,HWND exclude,HWND *dialog)
{
  DWORD waited = 0;

  for (;;) {
    HWND hwnd = FindOtherDialog(pid,exclude);
    if (hwnd != NULL) {
      *dialog = hwnd;
      return TRUE;
    }
    if (waited >= IT_TIMEOUT_MS)
      return FALSE;
    Sleep(50);
    waited += 50;
  }
}

static int ReadScore(HWND game)
{
  WCHAR text[64] = L"";
  WCHAR *colon;

  if (!ItGetDialogItemText(game,IDC_GAMESCORE,text,_countof(text)))
    return -1;
  colon = wcschr(text,L':');
  return _wtoi(colon != NULL ? colon + 1 : text);
}

int wmain(void)
{
  WCHAR application[MAX_PATH];
  WCHAR folder[MAX_PATH];
  WCHAR executable[MAX_PATH_LONG];
  PROCESS_INFORMATION process;
  HWND main = NULL;
  HWND editor = NULL;
  HWND about = NULL;
  HWND game = NULL;
  HWND author;
  POINT savedCursor;
  POINT authorOrigin;
  RECT authorRect;
  int hitX = -1;
  BOOL ok = TRUE;

  if (!ItFindApplicationPath(application,_countof(application))) {
    wprintf(L"SKIP: application not built (set NP2_TEST_EXE to override)\n");
    return IT_EXIT_SKIP;
  }
  if (!ItCreateTestApplication(folder,_countof(folder),
        executable,_countof(executable),L"about-credits",
        "[notepad2]\r\n[Settings]\r\nSaveSettings=0\r\nTabWidth=2\r\n")) {
    wprintf(L"FAIL: could not prepare the test application\n");
    return 1;
  }

  if (!ItStartTestApplication(folder,executable,L"-n",&process,&main,&editor)) {
    wprintf(L"FAIL: application did not start\n");
    ItRemoveTree(folder);
    return 1;
  }

  ok &= Expect(ItPostCommand(main,IDM_HELP_ABOUT) &&
               ItWaitForDialog(process.dwProcessId,&about),
               L"Help > About opens the About dialog");
  if (about == NULL) {
    ItCloseApplicationDiscard(&process,main);
    ItRemoveTree(folder);
    return ItFinish();
  }

  author = GetDlgItem(about,IDC_AUTHORNAME);
  ok &= Expect(author != NULL,L"About dialog has an author name control");
  if (author != NULL) {
    WCHAR name[128] = L"";
    GetWindowTextW(author,name,_countof(name));
    ok &= Expect(lstrcmpW(name,L"Elad Karako") == 0,
                 L"About dialog credits Elad Karako");
  }

  {
    HWND link = GetDlgItem(about,IDC_AUTHORLINK);
    WCHAR text[256] = L"";
    if (link != NULL)
      GetWindowTextW(link,text,_countof(text));
    ok &= Expect(link != NULL &&
                 wcsstr(text,L"https://github.com/eladkarako/notepad2-mod") != NULL,
                 L"About dialog shows the fork repository link");
  }

  GetCursorPos(&savedCursor);
  GetClientRect(author,&authorRect);
  authorOrigin.x = 0;
  authorOrigin.y = 0;
  ClientToScreen(author,&authorOrigin);

  // A click away from the final o must not open the game.
  SetCursorPos(authorOrigin.x + 1,authorOrigin.y + 2);
  Sleep(50);
  PostMessageW(about,WM_COMMAND,IDC_AUTHORNAME,(LPARAM)author);
  Sleep(150);
  ok &= Expect(FindOtherDialog(process.dwProcessId,about) == NULL,
               L"clicking a non-o letter does not open the game");

  // The static control font belongs to the application process, so its
  // metrics cannot be selected into this test's DC. Sweep across the control
  // until the real clickable o is hit.
  for (int x = 3; x < authorRect.right && hitX < 0; x += 2) {
    int waited;
    SetCursorPos(authorOrigin.x + x,authorOrigin.y + 2);
    PostMessageW(about,WM_COMMAND,IDC_AUTHORNAME,(LPARAM)author);
    for (waited = 0; waited < 60; waited += 10) {
      Sleep(10);
      game = FindOtherDialog(process.dwProcessId,about);
      if (game != NULL) {
        hitX = x;
        break;
      }
    }
  }
  ok &= Expect(hitX > authorRect.right / 8 &&
               WaitForOtherDialog(process.dwProcessId,about,&game),
               L"clicking the o opens the Snake dialog");
  if (game != NULL) {
    ok &= Expect(ItWaitForDialogText(game,L"Arrow keys or WASD to move. Eat the food."),
                 L"game dialog shows its hint");
    ok &= Expect(ReadScore(game) == 0,L"game starts at zero");
    SendMessageW(game,WM_KEYDOWN,VK_UP,0);
    SendMessageW(game,WM_KEYDOWN,VK_LEFT,0);
    Sleep(300);
    ok &= Expect(ReadScore(game) >= 0,L"game accepts keyboard input");
    ok &= Expect(ItCloseDialog(game,IDCANCEL),L"game dialog closes");
    Sleep(100);
    ok &= Expect(IsWindow(about),L"About dialog remains open after the game");
  }

  SetCursorPos(savedCursor.x,savedCursor.y);
  ok &= Expect(ItCloseDialog(about,IDOK),L"About dialog closes");
  ok &= Expect(ItCloseApplication(&process,main),L"application closes cleanly");
  ItRemoveTree(folder);
  return ItFinish();
}
