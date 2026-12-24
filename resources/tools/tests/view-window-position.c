// Window position command integration test.
//
// Verifies that Copy Window Position writes the current placement in /pos
// syntax and that Default Window Position moves the window away from a
// deliberately placed location.

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "integration_test.h"
#include "resource.h"

static void ExpectedPosition(HWND main,WCHAR *buffer,size_t count)
{
  WINDOWPLACEMENT wndpl;
  int x, y, cx, cy, max;

  wndpl.length = sizeof(wndpl);
  GetWindowPlacement(main,&wndpl);
  x = wndpl.rcNormalPosition.left;
  y = wndpl.rcNormalPosition.top;
  cx = wndpl.rcNormalPosition.right - wndpl.rcNormalPosition.left;
  cy = wndpl.rcNormalPosition.bottom - wndpl.rcNormalPosition.top;
  max = (IsZoomed(main) || (wndpl.flags & WPF_RESTORETOMAXIMIZED)) ? 1 : 0;
  swprintf_s(buffer,count,L"/pos %i,%i,%i,%i,%i",x,y,cx,cy,max);
}

static BOOL WaitForRectChange(HWND window,const RECT *previous,RECT *current)
{
  DWORD waited = 0;

  for (;;) {
    GetWindowRect(window,current);
    if (!EqualRect(previous,current))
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
  WCHAR expected[256];
  WCHAR clipboard[256];
  PROCESS_INFORMATION process;
  HWND main = NULL;
  HWND editor = NULL;
  HMONITOR monitor;
  MONITORINFO info;
  RECT initial;
  RECT placed;
  RECT moved;
  BOOL haveMonitor;
  BOOL ok = TRUE;

  if (!ItFindApplicationPath(application,_countof(application))) {
    wprintf(L"SKIP: application not built (set NP2_TEST_EXE to override)\n");
    return IT_EXIT_SKIP;
  }
  if (!ItCreateTestApplication(folder,_countof(folder),
        executable,_countof(executable),L"view-window-position",
        "[notepad2]\r\n[Settings]\r\nSaveSettings=0\r\nTabWidth=2\r\n")) {
    wprintf(L"FAIL: could not prepare the test application\n");
    return 1;
  }

  if (!ItStartTestApplication(folder,executable,L"-n",&process,&main,&editor)) {
    wprintf(L"FAIL: application did not start\n");
    ItRemoveTree(folder);
    return 1;
  }

  ExpectedPosition(main,expected,_countof(expected));
  ItSendCommand(main,CMD_COPYWINPOS);
  ok &= Expect(ItGetClipboardText(clipboard,_countof(clipboard)) &&
               lstrcmpW(clipboard,expected) == 0,
               L"copy window position writes the current /pos string");

  ShowWindow(main,SW_RESTORE);
  monitor = MonitorFromWindow(main,MONITOR_DEFAULTTONEAREST);
  ZeroMemory(&info,sizeof(info));
  info.cbSize = sizeof(info);
  haveMonitor = monitor != NULL && GetMonitorInfoW(monitor,&info) != 0;
  ok &= Expect(haveMonitor,
               L"the test can query the window monitor work area");
  if (haveMonitor) {
    GetWindowRect(main,&initial);
    SetWindowPos(main,NULL,info.rcWork.left + 16,info.rcWork.top + 16,
                 500,400,SWP_NOZORDER | SWP_NOACTIVATE);
    ok &= Expect(WaitForRectChange(main,&initial,&placed),
                 L"the test moves the window away from its first position");

    ItSendCommand(main,CMD_DEFAULTWINPOS);
    ok &= Expect(WaitForRectChange(main,&placed,&moved),
                 L"Default Window Position moves the window");
    ExpectedPosition(main,expected,_countof(expected));
    ItClearClipboard();
    ItSendCommand(main,CMD_COPYWINPOS);
    ok &= Expect(ItGetClipboardText(clipboard,_countof(clipboard)) &&
                 lstrcmpW(clipboard,expected) == 0,
                 L"copy window position matches the placement after moving");
  }

  ok &= Expect(ItCloseApplicationDiscard(&process,main),
               L"application closes cleanly");
  ItRemoveTree(folder);
  return ItFinish();
}
