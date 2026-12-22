// Edit case conversion integration test.
//
// Case commands transform the current selection only. Uppercase, lowercase,
// invert and sentence case are verified together with empty-selection no-ops.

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
        executable,_countof(executable),L"edit-case",
        "[notepad2]\r\n[Settings]\r\nSaveSettings=0\r\n")) {
    wprintf(L"FAIL: could not prepare the test application\n");
    return 1;
  }

  if (!ItStartTestApplication(folder,executable,L"-n",&process,&main,&editor)) {
    wprintf(L"FAIL: application did not start\n");
    ItRemoveTree(folder);
    return 1;
  }

  ItSetEditorText(editor,"hello World");
  ok &= Expect(ItWaitForEditorTextEquals(editor,"hello World"),
               L"editor accepts the initial text");

  ItSelectAll(editor);
  ItSendCommand(main,IDM_EDIT_CONVERTUPPERCASE);
  ok &= Expect(ItWaitForEditorTextEquals(editor,"HELLO WORLD"),
               L"uppercase converts the selection");
  ok &= Expect(ItEditorSelectionStart(editor) == 0 &&
               ItEditorSelectionEnd(editor) == 11,
               L"uppercase keeps the selection");

  ItSendCommand(main,IDM_EDIT_CONVERTLOWERCASE);
  ok &= Expect(ItWaitForEditorTextEquals(editor,"hello world"),
               L"lowercase converts the selection");

  ItEditorSetSelection(editor,0,5);
  ItSendCommand(main,IDM_EDIT_INVERTCASE);
  ok &= Expect(ItWaitForEditorTextEquals(editor,"HELLO world"),
               L"invert case swaps letter case in the selection");
  ok &= Expect(ItEditorSelectionStart(editor) == 0 &&
               ItEditorSelectionEnd(editor) == 5,
               L"invert case keeps the selection range");

  ItEditorSetCaret(editor,0);
  ItSendCommand(main,IDM_EDIT_CONVERTUPPERCASE);
  ItSendCommand(main,IDM_EDIT_INVERTCASE);
  ok &= Expect(ItEditorTextEquals(editor,"HELLO world"),
               L"case commands ignore an empty selection");

  ItSetEditorText(editor,"hello WORLD. bye NOW!");
  ok &= Expect(ItWaitForEditorTextEquals(editor,"hello WORLD. bye NOW!"),
               L"editor accepts sentence text");
  ItSelectAll(editor);
  ItSendCommand(main,IDM_EDIT_SENTENCECASE);
  ok &= Expect(ItWaitForEditorTextEquals(editor,"Hello world. Bye now!"),
               L"sentence case capitalizes sentence starts");

  ItSetEditorText(editor,"hELLO wORLD");
  ok &= Expect(ItWaitForEditorTextEquals(editor,"hELLO wORLD"),
               L"editor accepts title text");
  ItSelectAll(editor);
  ItSendCommand(main,IDM_EDIT_TITLECASE);
  ok &= Expect(ItWaitForEditorTextEquals(editor,"Hello World"),
               L"title case capitalizes each word");
  ok &= Expect(ItEditorSelectionStart(editor) == 0 &&
               ItEditorSelectionEnd(editor) == 11,
               L"title case keeps the selection range");

  ItSetEditorText(editor,"keep");
  ok &= Expect(ItWaitForEditorTextEquals(editor,"keep"),
               L"editor resets before the final check");
  ItEditorSetCaret(editor,2);
  ItSendCommand(main,IDM_EDIT_TITLECASE);
  ItSendCommand(main,IDM_EDIT_SENTENCECASE);
  ok &= Expect(ItEditorTextEquals(editor,"keep"),
               L"title and sentence case ignore an empty selection");

  ok &= Expect(ItCloseApplicationDiscard(&process,main),
               L"application closes cleanly");
  ItRemoveTree(folder);
  return ItFinish();
}
