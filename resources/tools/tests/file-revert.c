// File revert integration test.
//
// Opens a file, edits it, changes the file on disk and reverts: the modified
// document asks for confirmation, cancelling keeps the edit, accepting reloads
// the disk contents and restores the selection, and a clean document reverts
// without a prompt.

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
        executable,_countof(executable),L"file-revert",
        "[notepad2]\r\n[Settings]\r\nSaveSettings=0\r\nTabWidth=2\r\n")) {
    wprintf(L"FAIL: could not prepare the test application\n");
    return 1;
  }
  swprintf_s(filePath,_countof(filePath),L"%ls\\sample.txt",folder);
  if (!ItWriteText(filePath,"original\r\nsecond\r\n")) {
    wprintf(L"FAIL: could not write the sample file\n");
    ItRemoveTree(folder);
    return 1;
  }
  swprintf_s(arguments,_countof(arguments),L"-n \"%ls\"",filePath);

  if (!ItStartTestApplication(folder,executable,arguments,&process,&main,&editor)) {
    wprintf(L"FAIL: application did not start\n");
    ItRemoveTree(folder);
    return 1;
  }

  ok &= Expect(ItWaitForEditorTextEquals(editor,"original\r\nsecond\r\n"),
               L"sample file is loaded into the editor");
  ok &= Expect(ItWaitForTitleState(main,L"sample",FALSE),
               L"the loaded file starts unmodified");

  ItSetEditorText(editor,"modified\r\n");
  ok &= Expect(ItWaitForEditorTextEquals(editor,"modified\r\n"),
               L"editor accepts the modified text");
  ok &= Expect(ItWaitForTitleState(main,L"sample",TRUE),
               L"the title marks the document modified");

  if (!ItWriteText(filePath,"disk version\r\n")) {
    wprintf(L"FAIL: could not update the sample file on disk\n");
    ok = FALSE;
  }
  ItEditorSetSelection(editor,2,5);

  ok &= Expect(ItPostCommand(main,IDM_FILE_REVERT),
               L"Revert command is posted for a modified document");
  ok &= Expect(ItWaitForDialog(process.dwProcessId,&dialog),
               L"Revert asks for confirmation when the document is modified");
  ok &= Expect(ItWaitForDialogText(dialog,
                 L"Revert file to last saved state? Your changes will be lost!"),
               L"the confirmation explains that changes will be lost");
  ok &= Expect(ItCloseDialog(dialog,IDCANCEL),
               L"the revert confirmation can be cancelled");
  Sleep(150);
  ok &= Expect(ItEditorTextEquals(editor,"modified\r\n"),
               L"cancelling revert keeps the edited text");
  ok &= Expect(ItWaitForTitleState(main,L"sample",TRUE),
               L"cancelling revert keeps the modified title");
  ok &= Expect(ItEditorSelectionStart(editor) == 2 &&
               ItEditorSelectionEnd(editor) == 5,
               L"cancelling revert keeps the selection");

  ok &= Expect(ItPostCommand(main,IDM_FILE_REVERT),
               L"Revert command is posted again");
  ok &= Expect(ItWaitForDialog(process.dwProcessId,&dialog),
               L"Revert asks for confirmation again");
  ok &= Expect(ItCloseDialog(dialog,IDOK),
               L"the revert confirmation can be accepted");
  ok &= Expect(ItWaitForEditorTextEquals(editor,"disk version\r\n"),
               L"accepting revert reloads the file from disk");
  ok &= Expect(ItWaitForTitleState(main,L"sample",FALSE),
               L"reverting clears the modified title marker");
  ok &= Expect(ItEditorSelectionStart(editor) == 2 &&
               ItEditorSelectionEnd(editor) == 5,
               L"reverting restores the selection range");

  // A clean document reverts without a confirmation prompt.
  if (!ItWriteText(filePath,"second disk version\r\n")) {
    wprintf(L"FAIL: could not update the clean sample file on disk\n");
    ok = FALSE;
  }
  ok &= Expect(ItPostCommand(main,IDM_FILE_REVERT),
               L"Revert command is posted for a clean document");
  ok &= Expect(ItWaitForEditorTextEquals(editor,"second disk version\r\n"),
               L"a clean document reloads the disk contents immediately");
  ok &= Expect(ItWaitForTitleState(main,L"sample",FALSE),
               L"the clean revert leaves the title unmodified");

  ok &= Expect(ItCloseApplication(&process,main),
               L"application closes cleanly");
  ItRemoveTree(folder);
  return ItFinish();
}
