// RTL print integration test.
//
// Printing and page setup must not disturb the editor layout. An empty
// document is used for the print command, because Notepad2 reports it before
// opening a printer dialog, so the test never depends on an installed printer.

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "integration_test.h"
#include "resource.h"

int wmain(void)
{
  WCHAR application[MAX_PATH];
  WCHAR folder[MAX_PATH];
  WCHAR executable[MAX_PATH_LONG];
  PROCESS_INFORMATION process;
  HWND main = NULL;
  HWND editor = NULL;
  HWND dialog = NULL;
  BOOL ok = TRUE;

  if (!ItFindApplicationPath(application,_countof(application))) {
    wprintf(L"SKIP: application not built (set NP2_TEST_EXE to override)\n");
    return IT_EXIT_SKIP;
  }
  if (!ItCreateTestApplication(folder,_countof(folder),
        executable,_countof(executable),L"rtl-print",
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
               L"editor starts right-to-left");
  ok &= Expect(ItEditorLength(editor) == 0,L"document starts empty");

  ok &= Expect(ItPostCommand(main,IDM_FILE_PRINT),L"print command is posted");
  ok &= Expect(ItWaitForDialog(process.dwProcessId,&dialog),
               L"empty print reports a message");
  ok &= Expect(ItWaitForDialogText(dialog,
                 L"This document doesn't contain any text to be printed."),
               L"empty print message is shown");
  ok &= Expect(ItCloseDialog(dialog,IDOK),L"empty print message closes");
  ok &= Expect(WaitForSingleObject(process.hProcess,0) != WAIT_OBJECT_0,
               L"application survives the empty print command");
  ok &= Expect(ItEditorHasLayoutRTL(editor),
               L"empty print keeps the editor right-to-left");

  ok &= Expect(ItPostCommand(main,IDM_FILE_PAGESETUP),L"page setup command is posted");
  ok &= Expect(ItWaitForDialog(process.dwProcessId,&dialog),
               L"page setup dialog opens");
  ok &= Expect(ItCloseDialog(dialog,IDCANCEL),L"page setup dialog cancels");
  ok &= Expect(WaitForSingleObject(process.hProcess,0) != WAIT_OBJECT_0,
               L"application survives page setup");
  ok &= Expect(ItEditorHasLayoutRTL(editor),
               L"page setup keeps the editor right-to-left");

  ok &= Expect(ItCloseApplication(&process,main),L"application closes cleanly");
  ItRemoveTree(folder);
  return ItFinish();
}
