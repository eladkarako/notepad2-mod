// RTL shortcut integration test.
//
// With the RTL setting enabled, Ctrl+right Shift switches the editor to
// right-to-left layout and Ctrl+left Shift switches it back. Both Ctrl keys
// work, and the surrounding main window is never mirrored.

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "integration_test.h"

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
        executable,_countof(executable),L"rtl-toggle",
        "[notepad2]\r\n[Settings]\r\nSaveSettings=0\r\nRTL=1\r\n"
        "ShowLineNumbers=1\r\nTabWidth=2\r\n")) {
    wprintf(L"FAIL: could not prepare the test application\n");
    return 1;
  }

  if (!ItStartTestApplication(folder,executable,L"-n",&process,&main,&editor)) {
    wprintf(L"FAIL: application did not start\n");
    ItRemoveTree(folder);
    return 1;
  }

  ok &= Expect(ItWaitForEditorLayoutRTL(editor,TRUE),
               L"RTL setting starts the editor right-to-left");
  ok &= Expect((GetWindowLongPtrW(main,GWL_EXSTYLE) & WS_EX_LAYOUTRTL) == 0,
               L"main window starts unmirrored");

  ItSendRTLShortcut(main,editor,FALSE,FALSE);
  ok &= Expect(ItWaitForEditorLayoutRTL(editor,FALSE),
               L"Ctrl+left Shift returns the editor to left-to-right");
  ok &= Expect((GetWindowLongPtrW(main,GWL_EXSTYLE) & WS_EX_LAYOUTRTL) == 0,
               L"main window stays unmirrored after switching to LTR");

  ItSendRTLShortcut(main,editor,TRUE,FALSE);
  ok &= Expect(ItWaitForEditorLayoutRTL(editor,TRUE),
               L"Ctrl+right Shift returns the editor to right-to-left");

  ItSendRTLShortcut(main,editor,FALSE,TRUE);
  ok &= Expect(ItWaitForEditorLayoutRTL(editor,FALSE),
               L"Ctrl with the right Ctrl key switches the editor back to LTR");

  ItSendRTLShortcut(main,editor,TRUE,TRUE);
  ok &= Expect(ItWaitForEditorLayoutRTL(editor,TRUE),
               L"Ctrl with the right Ctrl key switches the editor to RTL");

  ok &= Expect((GetWindowLongPtrW(main,GWL_EXSTYLE) & WS_EX_LAYOUTRTL) == 0,
               L"main window is never mirrored by the shortcuts");

  ok &= Expect(ItCloseApplication(&process,main),L"application closes cleanly");
  ItRemoveTree(folder);
  return ItFinish();
}
