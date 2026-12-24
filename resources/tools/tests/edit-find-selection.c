// Find next/previous selection integration test.
//
// Drives the selection-based find commands with an existing selection and
// verifies the word-at-caret fallback when the selection is empty.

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
  BOOL ok = TRUE;

  if (!ItFindApplicationPath(application,_countof(application))) {
    wprintf(L"SKIP: application not built (set NP2_TEST_EXE to override)\n");
    return IT_EXIT_SKIP;
  }
  if (!ItCreateTestApplication(folder,_countof(folder),
        executable,_countof(executable),L"edit-find-selection",
        "[notepad2]\r\n[Settings]\r\nSaveSettings=0\r\nTabWidth=2\r\n")) {
    wprintf(L"FAIL: could not prepare the test application\n");
    return 1;
  }

  if (!ItStartTestApplication(folder,executable,L"-n",&process,&main,&editor)) {
    wprintf(L"FAIL: application did not start\n");
    ItRemoveTree(folder);
    return 1;
  }

  ItSetEditorText(editor,"alpha beta alpha beta gamma");
  ok &= Expect(ItWaitForEditorTextEquals(editor,
                 "alpha beta alpha beta gamma"),
               L"editor accepts repeated words for selection search");

  ItEditorSetSelection(editor,0,5);
  ItSendCommand(main,CMD_FINDNEXTSEL);
  ok &= Expect(ItEditorSelectionStart(editor) == 11 &&
               ItEditorSelectionEnd(editor) == 16,
               L"find next selection selects the next occurrence");
  ItSendCommand(main,CMD_FINDPREVSEL);
  ok &= Expect(ItEditorSelectionStart(editor) == 0 &&
               ItEditorSelectionEnd(editor) == 5,
               L"find previous selection selects the previous occurrence");

  ItEditorSetSelection(editor,17,21);
  ItSendCommand(main,CMD_FINDPREVSEL);
  ok &= Expect(ItEditorSelectionStart(editor) == 6 &&
               ItEditorSelectionEnd(editor) == 10,
               L"find previous selection searches backward from the selection");

  ItEditorSetCaret(editor,7);
  ItSendCommand(main,CMD_FINDNEXTSEL);
  ok &= Expect(ItEditorSelectionStart(editor) == 17 &&
               ItEditorSelectionEnd(editor) == 21,
               L"find next selection falls back to the word at the caret");

  ok &= Expect(ItCloseApplicationDiscard(&process,main),
               L"application closes cleanly");
  ItRemoveTree(folder);
  return ItFinish();
}
