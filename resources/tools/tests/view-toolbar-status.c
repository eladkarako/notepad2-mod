// Toolbar and status bar integration test.
//
// Toggles the toolbar rebar and status bar through the real application,
// checking their visibility and menu check marks.

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "integration_test.h"
#include "resource.h"

#define TEST_IDC_STATUSBAR 0xFB00
#define TEST_IDC_REBAR     0xFB02

static BOOL MenuChecked(HWND main,UINT command)
{
  UINT state;

  SendMessageTimeoutW(main,WM_INITMENU,(WPARAM)GetMenu(main),0,
                      SMTO_ABORTIFHUNG,IT_TIMEOUT_MS,NULL);
  state = ItMenuCommandState(main,command);
  return state != 0xFFFFFFFF && (state & MF_CHECKED) != 0;
}

static BOOL WaitForWindowVisible(HWND window,BOOL visible)
{
  DWORD waited = 0;

  for (;;) {
    if ((IsWindowVisible(window) != FALSE) == visible)
      return TRUE;
    if (waited >= IT_TIMEOUT_MS)
      return FALSE;
    Sleep(50);
    waited += 50;
  }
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
  HWND rebar = NULL;
  HWND status = NULL;
  BOOL ok = TRUE;

  if (!ItFindApplicationPath(application,_countof(application))) {
    wprintf(L"SKIP: application not built (set NP2_TEST_EXE to override)\n");
    return IT_EXIT_SKIP;
  }
  if (!ItCreateTestApplication(folder,_countof(folder),
        executable,_countof(executable),L"view-toolbar-status",
        "[notepad2]\r\n[Settings]\r\nSaveSettings=0\r\n"
        "ShowToolbar=1\r\nShowStatusbar=1\r\nTabWidth=2\r\n")) {
    wprintf(L"FAIL: could not prepare the test application\n");
    return 1;
  }

  if (!ItStartTestApplication(folder,executable,L"-n",&process,&main,&editor)) {
    wprintf(L"FAIL: application did not start\n");
    ItRemoveTree(folder);
    return 1;
  }

  rebar = GetDlgItem(main,TEST_IDC_REBAR);
  status = GetDlgItem(main,TEST_IDC_STATUSBAR);
  ok &= Expect(rebar != NULL && status != NULL,
               L"main window creates the rebar and status bar");
  ok &= Expect(IsWindowVisible(rebar) && IsWindowVisible(status),
               L"toolbar and status bar start visible");
  ok &= Expect(MenuChecked(main,IDM_VIEW_TOOLBAR) == TRUE,
               L"toolbar menu item starts checked");
  ok &= Expect(MenuChecked(main,IDM_VIEW_STATUSBAR) == TRUE,
               L"status bar menu item starts checked");

  ItSendCommand(main,IDM_VIEW_TOOLBAR);
  ok &= Expect(WaitForWindowVisible(rebar,FALSE),
               L"View Toolbar hides the rebar");
  ok &= Expect(WaitForMenuChecked(main,IDM_VIEW_TOOLBAR,FALSE),
               L"toolbar menu item becomes unchecked");
  ok &= Expect(IsWindowVisible(status),
               L"hiding the toolbar leaves the status bar visible");

  ItSendCommand(main,IDM_VIEW_TOOLBAR);
  ok &= Expect(WaitForWindowVisible(rebar,TRUE),
               L"View Toolbar shows the rebar again");
  ok &= Expect(WaitForMenuChecked(main,IDM_VIEW_TOOLBAR,TRUE),
               L"toolbar menu item becomes checked");

  ItSendCommand(main,IDM_VIEW_STATUSBAR);
  ok &= Expect(WaitForWindowVisible(status,FALSE),
               L"View Status Bar hides the status bar");
  ok &= Expect(WaitForMenuChecked(main,IDM_VIEW_STATUSBAR,FALSE),
               L"status bar menu item becomes unchecked");
  ok &= Expect(IsWindowVisible(rebar),
               L"hiding the status bar leaves the toolbar visible");

  ItSendCommand(main,IDM_VIEW_STATUSBAR);
  ok &= Expect(WaitForWindowVisible(status,TRUE),
               L"View Status Bar shows the status bar again");
  ok &= Expect(WaitForMenuChecked(main,IDM_VIEW_STATUSBAR,TRUE),
               L"status bar menu item becomes checked");

  ok &= Expect(ItCloseApplication(&process,main),
               L"application closes cleanly");
  ItRemoveTree(folder);
  return ItFinish();
}
