// Selection command integration test.
//
// Covers selecting all text, the word at the caret (including whitespace
// fallback), and selecting the current line.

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
        executable,_countof(executable),L"edit-selection",
        "[notepad2]\r\n[Settings]\r\nSaveSettings=0\r\n")) {
    wprintf(L"FAIL: could not prepare the test application\n");
    return 1;
  }

  if (!ItStartTestApplication(folder,executable,L"-n",&process,&main,&editor)) {
    wprintf(L"FAIL: application did not start\n");
    ItRemoveTree(folder);
    return 1;
  }

  ItSetEditorText(editor,"alpha beta\r\ngamma  \r\n  delta");
  ok &= Expect(ItWaitForEditorTextEquals(editor,
                 "alpha beta\r\ngamma  \r\n  delta"),
               L"editor accepts multi-line text");

  ItEditorSetCaret(editor,7);
  ItSendCommand(main,IDM_EDIT_SELECTWORD);
  ok &= Expect(ItEditorSelectionStart(editor) == 6 &&
               ItEditorSelectionEnd(editor) == 10,
               L"select word selects the word at the caret");

  ItEditorSetSelection(editor,1,4);
  ItSendCommand(main,IDM_EDIT_SELECTWORD);
  ok &= Expect(ItEditorSelectionStart(editor) == 0 &&
               ItEditorSelectionEnd(editor) == 10,
               L"select word selects the line text when already selecting");

  ItSetEditorText(editor,"one  two");
  ok &= Expect(ItWaitForEditorTextEquals(editor,"one  two"),
               L"editor resets for whitespace fallback");
  ItEditorSetCaret(editor,4);
  ItSendCommand(main,IDM_EDIT_SELECTWORD);
  ok &= Expect(ItEditorSelectionStart(editor) == 5 &&
               ItEditorSelectionEnd(editor) == 8,
               L"select word from whitespace selects the following word");

  ItSetEditorText(editor,"alpha\r\nbeta\r\ngamma");
  ok &= Expect(ItWaitForEditorTextEquals(editor,"alpha\r\nbeta\r\ngamma"),
               L"editor resets for line selection");
  ItEditorSetCaret(editor,8);
  ItSendCommand(main,IDM_EDIT_SELECTLINE);
  ok &= Expect(ItEditorSelectionStart(editor) == 7 &&
               ItEditorSelectionEnd(editor) == 13,
               L"select line selects the current line with its line ending");
  ok &= Expect(ItEditorSelectionStart(editor) == 7 &&
               SendMessageW(editor,SCI_GETCURRENTPOS,0,0) == 13,
               L"select line places the caret at the selection end");

  ItSendCommand(main,IDM_EDIT_SELECTALL);
  ok &= Expect(ItEditorSelectionStart(editor) == 0 &&
               ItEditorSelectionEnd(editor) == 18,
               L"select all selects the whole document");

  ItSetEditorText(editor,"alpha beta");
  ok &= Expect(ItWaitForEditorTextEquals(editor,"alpha beta"),
               L"editor resets for selection jump checks");
  ItEditorSetSelection(editor,2,8);
  ItSendCommand(main,CMD_JUMP2SELSTART);
  ok &= Expect(ItEditorSelectionStart(editor) == 2 &&
               ItEditorSelectionEnd(editor) == 8 &&
               SendMessageW(editor,SCI_GETCURRENTPOS,0,0) == 2,
               L"goto selection start moves the caret to the selection start");
  ItSendCommand(main,CMD_JUMP2SELEND);
  ok &= Expect(ItEditorSelectionStart(editor) == 2 &&
               ItEditorSelectionEnd(editor) == 8 &&
               SendMessageW(editor,SCI_GETCURRENTPOS,0,0) == 8,
               L"goto selection end moves the caret to the selection end");
  ItEditorSetSelection(editor,8,2);
  ItSendCommand(main,CMD_JUMP2SELSTART);
  ok &= Expect(ItEditorSelectionStart(editor) == 2 &&
               ItEditorSelectionEnd(editor) == 8 &&
               SendMessageW(editor,SCI_GETCURRENTPOS,0,0) == 2,
               L"goto selection start keeps the caret at a reverse start");
  ItEditorSetSelection(editor,8,2);
  ItSendCommand(main,CMD_JUMP2SELEND);
  ok &= Expect(ItEditorSelectionStart(editor) == 2 &&
               ItEditorSelectionEnd(editor) == 8 &&
               SendMessageW(editor,SCI_GETCURRENTPOS,0,0) == 8,
               L"goto selection end moves a reverse caret to the end");

  ok &= Expect(ItCloseApplicationDiscard(&process,main),
               L"application closes cleanly");
  ItRemoveTree(folder);
  return ItFinish();
}
