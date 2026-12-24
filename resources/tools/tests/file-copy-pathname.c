// Copy pathname integration test.
//
// Checks that the File menu command copies the untitled placeholder for a new
// document and the full file path for an opened file.

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "integration_test.h"
#include "resource.h"

int wmain(void)
{
  WCHAR application[MAX_PATH];
  WCHAR folder[MAX_PATH];
  WCHAR executable[MAX_PATH_LONG];
  WCHAR filePath[MAX_PATH_LONG];
  WCHAR arguments[MAX_PATH_LONG];
  WCHAR clipboard[MAX_PATH_LONG];
  PROCESS_INFORMATION process;
  HWND main = NULL;
  HWND editor = NULL;
  BOOL ok = TRUE;

  if (!ItFindApplicationPath(application,_countof(application))) {
    wprintf(L"SKIP: application not built (set NP2_TEST_EXE to override)\n");
    return IT_EXIT_SKIP;
  }
  if (!ItCreateTestApplication(folder,_countof(folder),
        executable,_countof(executable),L"file-copy-pathname",
        "[notepad2]\r\n[Settings]\r\nSaveSettings=0\r\nTabWidth=2\r\n")) {
    wprintf(L"FAIL: could not prepare the test application\n");
    return 1;
  }

  if (!ItStartTestApplication(folder,executable,L"-n",&process,&main,&editor)) {
    wprintf(L"FAIL: untitled application did not start\n");
    ItRemoveTree(folder);
    return 1;
  }

  ItClearClipboard();
  ItSendCommand(main,CMD_COPYPATHNAME);
  ok &= Expect(ItGetClipboardText(clipboard,_countof(clipboard)) &&
               lstrcmpW(clipboard,L"Untitled") == 0,
               L"copy pathname copies the untitled placeholder");
  ok &= Expect(ItCloseApplicationDiscard(&process,main),
               L"untitled application closes cleanly");

  swprintf_s(filePath,_countof(filePath),L"%ls\\sample.txt",folder);
  if (!ItWriteText(filePath,"path sample\r\n")) {
    wprintf(L"FAIL: could not create the sample file\n");
    ItRemoveTree(folder);
    return 1;
  }
  swprintf_s(arguments,_countof(arguments),L"-n \"%ls\"",filePath);

  if (!ItStartTestApplication(folder,executable,arguments,&process,&main,&editor)) {
    wprintf(L"FAIL: file application did not start\n");
    ItRemoveTree(folder);
    return 1;
  }
  ok &= Expect(ItWaitForEditorTextEquals(editor,"path sample\r\n"),
               L"sample file is loaded into the editor");

  ItClearClipboard();
  ItSendCommand(main,CMD_COPYPATHNAME);
  ok &= Expect(ItGetClipboardText(clipboard,_countof(clipboard)) &&
               lstrcmpW(clipboard,filePath) == 0,
               L"copy pathname copies the full path of the current file");

  ok &= Expect(ItCloseApplicationDiscard(&process,main),
               L"file application closes cleanly");
  ItRemoveTree(folder);
  return ItFinish();
}
