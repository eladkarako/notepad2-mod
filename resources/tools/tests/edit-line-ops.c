// Edit line operations integration test.
//
// Exercises duplicate/delete/copy/cut lines, moving lines, deleting to the
// start or end of a line, and joining selected lines.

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
  WCHAR clipboard[256];
  BOOL ok = TRUE;

  if (!ItFindApplicationPath(application,_countof(application))) {
    wprintf(L"SKIP: application not built (set NP2_TEST_EXE to override)\n");
    return IT_EXIT_SKIP;
  }
  if (!ItCreateTestApplication(folder,_countof(folder),
        executable,_countof(executable),L"edit-line-ops",
        "[notepad2]\r\n[Settings]\r\nSaveSettings=0\r\n")) {
    wprintf(L"FAIL: could not prepare the test application\n");
    return 1;
  }

  if (!ItStartTestApplication(folder,executable,L"-n",&process,&main,&editor)) {
    wprintf(L"FAIL: application did not start\n");
    ItRemoveTree(folder);
    return 1;
  }

  ItSetEditorText(editor,"one\r\ntwo\r\nthree");
  ok &= Expect(ItWaitForEditorTextEquals(editor,"one\r\ntwo\r\nthree"),
               L"editor accepts three lines");
  ItEditorSetCaret(editor,5);
  ItSendCommand(main,IDM_EDIT_DUPLICATELINE);
  ok &= Expect(ItWaitForEditorTextEquals(editor,
                 "one\r\ntwo\r\ntwo\r\nthree"),
               L"duplicate line copies the caret line");

  ItSetEditorText(editor,"a\r\nb\r\nc");
  ok &= Expect(ItWaitForEditorTextEquals(editor,"a\r\nb\r\nc"),
               L"editor resets for duplicate/delete checks");
  ItEditorSetCaret(editor,3);
  ItSendCommand(main,IDM_EDIT_DUPLICATELINE);
  ok &= Expect(ItWaitForEditorTextEquals(editor,"a\r\nb\r\nb\r\nc"),
               L"duplicate line works on the middle line");
  ItEditorSetCaret(editor,5);
  ItSendCommand(main,IDM_EDIT_DELETELINE);
  ok &= Expect(ItWaitForEditorTextEquals(editor,"a\r\nb\r\nc"),
               L"delete line removes the caret line");

  ItEditorSetCaret(editor,3);
  ItSendCommand(main,IDM_EDIT_MOVELINEUP);
  ok &= Expect(ItWaitForEditorTextEquals(editor,"b\r\na\r\nc"),
               L"move line up swaps with the previous line");
  ItEditorSetCaret(editor,0);
  ItSendCommand(main,IDM_EDIT_MOVELINEDOWN);
  ok &= Expect(ItWaitForEditorTextEquals(editor,"a\r\nb\r\nc"),
               L"move line down swaps with the next line");

  ItSetEditorText(editor,"first\r\nsecond");
  ok &= Expect(ItWaitForEditorTextEquals(editor,"first\r\nsecond"),
               L"editor resets for clipboard line checks");
  ItEditorSetCaret(editor,2);
  ItSendCommand(main,IDM_EDIT_COPYLINE);
  ok &= Expect(ItGetClipboardText(clipboard,_countof(clipboard)) &&
               wcscmp(clipboard,L"first\r\n") == 0,
               L"copy line places the full line on the clipboard");
  ItSendCommand(main,IDM_EDIT_CUTLINE);
  ok &= Expect(ItWaitForEditorTextEquals(editor,"second"),
               L"cut line removes the caret line");
  ok &= Expect(ItGetClipboardText(clipboard,_countof(clipboard)) &&
               wcscmp(clipboard,L"first\r\n") == 0,
               L"cut line copies the removed line");

  ItSetEditorText(editor,"abcdef");
  ok &= Expect(ItWaitForEditorTextEquals(editor,"abcdef"),
               L"editor resets for line deletion checks");
  ItEditorSetCaret(editor,3);
  ItSendCommand(main,IDM_EDIT_DELETELINELEFT);
  ok &= Expect(ItWaitForEditorTextEquals(editor,"def"),
               L"delete line left removes text before the caret");
  ItEditorSetCaret(editor,0);
  ItSendCommand(main,IDM_EDIT_DELETELINERIGHT);
  ok &= Expect(ItWaitForEditorTextEquals(editor,""),
               L"delete line right removes text after the caret");

  ItSetEditorText(editor,"alpha\r\nbeta\r\ngamma\r\ndelta");
  ok &= Expect(ItWaitForEditorTextEquals(editor,
                 "alpha\r\nbeta\r\ngamma\r\ndelta"),
               L"editor accepts lines for joining");
  ItEditorSetSelection(editor,0,11);
  ItSendCommand(main,IDM_EDIT_JOINLINESEX);
  ok &= Expect(ItWaitForEditorTextEquals(editor,
                 "alpha beta\r\ngamma\r\ndelta"),
               L"join lines joins selected lines with a space");

  ok &= Expect(ItCloseApplicationDiscard(&process,main),
               L"application closes cleanly");
  ItRemoveTree(folder);
  return ItFinish();
}
