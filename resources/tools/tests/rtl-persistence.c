// RTL persistence integration test.
//
// The RTL setting is loaded from the implicit settings file and written back
// when settings are saved. The Ctrl+Shift shortcuts only change the live
// layout, so saving must keep the configured value rather than the state the
// shortcut produced.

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
  HWND dialog = NULL;
  BOOL ok = TRUE;

  if (!ItFindApplicationPath(application,_countof(application))) {
    wprintf(L"SKIP: application not built (set NP2_TEST_EXE to override)\n");
    return IT_EXIT_SKIP;
  }

  // A saved RTL=0 setting starts and stays left-to-right, and closing writes
  // the complete settings section back to the file.
  if (!ItCreateTestApplication(folder,_countof(folder),
        executable,_countof(executable),L"rtl-persist-off",
        "[notepad2]\r\n[Settings]\r\nSaveSettings=1\r\nRTL=0\r\n"
        "ShowLineNumbers=1\r\nTabWidth=2\r\n")) {
    wprintf(L"FAIL: could not prepare the first test application\n");
    return 1;
  }
  swprintf_s(iniFile,_countof(iniFile),L"%ls\\notepad2.ini",folder);

  if (!ItStartTestApplication(folder,executable,L"-n",&process,&main,&editor)) {
    wprintf(L"FAIL: first application did not start\n");
    ItRemoveTree(folder);
    return 1;
  }
  ok &= Expect(!ItEditorHasLayoutRTL(editor),
               L"RTL=0 starts the editor left-to-right");
  ItSendRTLShortcut(main,editor,TRUE,FALSE);
  ok &= Expect(!ItEditorHasLayoutRTL(editor),
               L"the RTL shortcut does nothing while RTL=0");
  ok &= Expect(ItCloseApplication(&process,main),L"first application closes cleanly");

  ok &= Expect(ItFileContains(iniFile,"RTL=0"),
               L"saving keeps the configured RTL=0 value");
  ok &= Expect(ItFileContains(iniFile,"WordWrap=0"),
               L"closing rewrites the full settings section");

  if (!ItStartTestApplication(folder,executable,L"-n",&process,&main,&editor)) {
    wprintf(L"FAIL: first application did not restart\n");
    ItRemoveTree(folder);
    return 1;
  }
  ok &= Expect(!ItEditorHasLayoutRTL(editor),
               L"RTL=0 still starts left-to-right after saving");
  ok &= Expect(ItCloseApplication(&process,main),L"restarted application closes cleanly");
  ItRemoveTree(folder);

  // A saved RTL=1 setting survives a runtime switch to LTR, and the
  // "Save Settings Now" command reports success.
  if (!ItCreateTestApplication(folder,_countof(folder),
        executable,_countof(executable),L"rtl-persist-on",
        "[notepad2]\r\n[Settings]\r\nSaveSettings=1\r\nRTL=1\r\n"
        "ShowLineNumbers=1\r\nTabWidth=2\r\n")) {
    wprintf(L"FAIL: could not prepare the second test application\n");
    return 1;
  }
  swprintf_s(iniFile,_countof(iniFile),L"%ls\\notepad2.ini",folder);

  if (!ItStartTestApplication(folder,executable,L"-n",&process,&main,&editor)) {
    wprintf(L"FAIL: second application did not start\n");
    ItRemoveTree(folder);
    return 1;
  }
  ok &= Expect(ItWaitForEditorLayoutRTL(editor,TRUE),
               L"RTL=1 starts the editor right-to-left");
  ItSendRTLShortcut(main,editor,FALSE,FALSE);
  ok &= Expect(ItWaitForEditorLayoutRTL(editor,FALSE),
               L"shortcut switches the live editor to LTR");

  ok &= Expect(ItPostCommand(main,IDM_VIEW_SAVESETTINGSNOW),
               L"Save Settings Now command is posted");
  ok &= Expect(ItWaitForDialog(process.dwProcessId,&dialog),
               L"Save Settings Now reports success");
  ok &= Expect(ItWaitForDialogText(dialog,
                 L"The current program settings have been saved."),
               L"save confirmation describes the result");
  ok &= Expect(ItCloseDialog(dialog,IDOK),L"save confirmation closes");
  ok &= Expect(ItFileContains(iniFile,"RTL=1"),
               L"Save Settings Now keeps the configured RTL=1 value");
  ok &= Expect(ItCloseApplication(&process,main),L"second application closes cleanly");

  if (!ItStartTestApplication(folder,executable,L"-n",&process,&main,&editor)) {
    wprintf(L"FAIL: second application did not restart\n");
    ItRemoveTree(folder);
    return 1;
  }
  ok &= Expect(ItWaitForEditorLayoutRTL(editor,TRUE),
               L"RTL=1 still starts right-to-left after saving");
  ok &= Expect(ItCloseApplication(&process,main),L"final application closes cleanly");
  ItRemoveTree(folder);

  return ItFinish();
}
