// Always On Top integration test.
//
// Toggles the topmost window state from the Settings menu and checks that the
// saved AlwaysOnTop setting is applied on startup.

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "integration_test.h"
#include "resource.h"

static BOOL IsTopMost(HWND window)
{
  return (GetWindowLongPtrW(window,GWL_EXSTYLE) & WS_EX_TOPMOST) != 0;
}

static BOOL WaitForTopMost(HWND window,BOOL topmost)
{
  DWORD waited = 0;

  for (;;) {
    if (IsTopMost(window) == topmost)
      return TRUE;
    if (waited >= IT_TIMEOUT_MS)
      return FALSE;
    Sleep(50);
    waited += 50;
  }
}

static BOOL MenuChecked(HWND main,UINT command)
{
  UINT state;

  SendMessageTimeoutW(main,WM_INITMENU,(WPARAM)GetMenu(main),0,
                      SMTO_ABORTIFHUNG,IT_TIMEOUT_MS,NULL);
  state = ItMenuCommandState(main,command);
  return state != 0xFFFFFFFF && (state & MF_CHECKED) != 0;
}

static BOOL WaitForMenuChecked(HWND main,UINT command,BOOL checked)
{
  DWORD waited = 0;

  for (;;) {
    if (MenuChecked(main,command) == checked)
      return TRUE;
    if (waited >= IT_TIMEOUT_MS)
      return FALSE;
    Sleep(50);
    waited += 50;
  }
}

int wmain(void)
{
  WCHAR application[MAX_PATH];
  WCHAR folder[MAX_PATH];
  WCHAR executable[MAX_PATH_LONG];
  PROCESS_INFORMATION process;
  HWND main = NULL;
  HWND editor = NULL;
  BOOL ok = TRUE;

  if (!ItFindApplicationPath(application,_countof(application))) {
    wprintf(L"SKIP: application not built (set NP2_TEST_EXE to override)\n");
    return IT_EXIT_SKIP;
  }
  if (!ItCreateTestApplication(folder,_countof(folder),
        executable,_countof(executable),L"view-alwaysontop",
        "[notepad2]\r\n[Settings]\r\nSaveSettings=0\r\n"
        "AlwaysOnTop=0\r\nTabWidth=2\r\n")) {
    wprintf(L"FAIL: could not prepare the test application\n");
    return 1;
  }

  if (!ItStartTestApplication(folder,executable,L"-n",&process,&main,&editor)) {
    wprintf(L"FAIL: application did not start\n");
    ItRemoveTree(folder);
    return 1;
  }

  ok &= Expect(!IsTopMost(main),
               L"window does not start topmost with AlwaysOnTop=0");
  ok &= Expect(MenuChecked(main,IDM_VIEW_ALWAYSONTOP) == FALSE,
               L"Always On Top menu item starts unchecked");

  ItSendCommand(main,IDM_VIEW_ALWAYSONTOP);
  ok &= Expect(WaitForTopMost(main,TRUE),
               L"Always On Top makes the window topmost");
  ok &= Expect(WaitForMenuChecked(main,IDM_VIEW_ALWAYSONTOP,TRUE),
               L"Always On Top menu item becomes checked");

  ItSendCommand(main,IDM_VIEW_ALWAYSONTOP);
  ok &= Expect(WaitForTopMost(main,FALSE),
               L"Always On Top removes the topmost state");
  ok &= Expect(WaitForMenuChecked(main,IDM_VIEW_ALWAYSONTOP,FALSE),
               L"Always On Top menu item becomes unchecked");

  ok &= Expect(ItCloseApplication(&process,main),
               L"application closes cleanly");
  ItRemoveTree(folder);

  if (!ItCreateTestApplication(folder,_countof(folder),
        executable,_countof(executable),L"view-alwaysontop-saved",
        "[notepad2]\r\n[Settings]\r\nSaveSettings=0\r\n"
        "AlwaysOnTop=1\r\nTabWidth=2\r\n")) {
    wprintf(L"FAIL: could not prepare the saved-state application\n");
    return 1;
  }
  if (!ItStartTestApplication(folder,executable,L"-n",&process,&main,&editor)) {
    wprintf(L"FAIL: saved-state application did not start\n");
    ItRemoveTree(folder);
    return 1;
  }

  ok &= Expect(WaitForTopMost(main,TRUE),
               L"AlwaysOnTop=1 starts the window topmost");
  ok &= Expect(MenuChecked(main,IDM_VIEW_ALWAYSONTOP) == TRUE,
               L"Always On Top menu item starts checked from settings");
  ItSendCommand(main,IDM_VIEW_ALWAYSONTOP);
  ok &= Expect(WaitForTopMost(main,FALSE),
               L"toggling off removes the startup topmost state");
  ok &= Expect(WaitForMenuChecked(main,IDM_VIEW_ALWAYSONTOP,FALSE),
               L"menu item becomes unchecked after turning it off");

  ok &= Expect(ItCloseApplication(&process,main),
               L"saved-state application closes cleanly");
  ItRemoveTree(folder);
  return ItFinish();
}
