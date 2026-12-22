// RTL default-off integration test.
//
// The RTL setting is disabled by default. Even with the setting enabled, the
// Ctrl+right/left Shift shortcuts must do nothing while RTL is off, and only
// the editor is ever mirrored, never the main window.

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "integration_test.h"
#include "resource.h"

int wmain(void)
{
  WCHAR application[MAX_PATH];
  WCHAR folder[MAX_PATH];
  WCHAR executable[MAX_PATH_LONG];
  WCHAR iniFile[MAX_PATH_LONG];
  PROCESS_INFORMATION process;
  HWND main = NULL;
  HWND editor = NULL;
  BOOL ok = TRUE;

  if (!ItFindApplicationPath(application,_countof(application))) {
    wprintf(L"SKIP: application not built (set NP2_TEST_EXE to override)\n");
    return IT_EXIT_SKIP;
  }
  if (!ItCreateTempFolder(folder,_countof(folder),L"rtl-default-off")) {
    wprintf(L"FAIL: could not create a temporary folder\n");
    return 1;
  }
  if (!ItCopyApplication(application,folder,executable,_countof(executable))) {
    wprintf(L"FAIL: could not copy the application\n");
    ItRemoveTree(folder);
    return 1;
  }

  swprintf_s(iniFile,_countof(iniFile),L"%ls\\notepad2.ini",folder);
  if (!ItWriteText(iniFile,
        "[notepad2]\r\n[Settings]\r\nSaveSettings=0\r\nTabWidth=2\r\n"
        "TabsAsSpaces=0\r\nShowLineNumbers=1\r\n")) {
    wprintf(L"FAIL: could not write the settings file\n");
    ItRemoveTree(folder);
    return 1;
  }

  if (!ItStartTestApplication(folder,executable,L"-n",&process,&main,&editor)) {
    wprintf(L"FAIL: application did not start\n");
    ItRemoveTree(folder);
    return 1;
  }

  ok &= Expect(!ItEditorHasLayoutRTL(editor),
               L"editor starts left-to-right without an RTL setting");
  ok &= Expect((GetWindowLongPtrW(main,GWL_EXSTYLE) & WS_EX_LAYOUTRTL) == 0,
               L"main window is not mirrored");

  ItSendRTLShortcut(main,editor,TRUE,FALSE);
  ok &= Expect(!ItEditorHasLayoutRTL(editor),
               L"Ctrl+right Shift does nothing while RTL is off");

  ItSendRTLShortcut(main,editor,FALSE,FALSE);
  ok &= Expect(!ItEditorHasLayoutRTL(editor),
               L"Ctrl+left Shift does nothing while RTL is off");

  ok &= Expect((GetWindowLongPtrW(main,GWL_EXSTYLE) & WS_EX_LAYOUTRTL) == 0,
               L"main window remains unmirrored after the shortcuts");

  ok &= Expect(ItCloseApplication(&process,main),L"application closes cleanly");
  ItRemoveTree(folder);
  return ItFinish();
}
