// Clipboard edit command integration test.
//
// Checks copy, paste, copy all, cut, swap and clear against the real
// clipboard while verifying that the selection and clipboard state match the
// documented command behavior.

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
        executable,_countof(executable),L"edit-clipboard",
        "[notepad2]\r\n[Settings]\r\nSaveSettings=0\r\n")) {
    wprintf(L"FAIL: could not prepare the test application\n");
    return 1;
  }

  if (!ItStartTestApplication(folder,executable,L"-n",&process,&main,&editor)) {
    wprintf(L"FAIL: application did not start\n");
    ItRemoveTree(folder);
    return 1;
  }

  ItSetEditorText(editor,"alpha beta");
  ok &= Expect(ItWaitForEditorTextEquals(editor,"alpha beta"),
               L"editor accepts initial text");

  ItEditorSetSelection(editor,0,5);
  ItSendCommand(main,IDM_EDIT_COPY);
  ok &= Expect(ItGetClipboardText(clipboard,_countof(clipboard)) &&
               wcscmp(clipboard,L"alpha") == 0,
               L"copy places the selection on the clipboard");
  ok &= Expect(ItEditorTextEquals(editor,"alpha beta"),
               L"copy leaves the document unchanged");
  ok &= Expect(ItEditorSelectionStart(editor) == 0 &&
               ItEditorSelectionEnd(editor) == 5,
               L"copy keeps the selection");

  ItEditorSetCaret(editor,10);
  ItSendCommand(main,IDM_EDIT_PASTE);
  ok &= Expect(ItWaitForEditorTextEquals(editor,"alpha betaalpha"),
               L"paste inserts the clipboard at the caret");
  ok &= Expect(ItGetClipboardText(clipboard,_countof(clipboard)) &&
               wcscmp(clipboard,L"alpha") == 0,
               L"paste keeps the clipboard contents");

  ItSendCommand(main,IDM_EDIT_CLEARCLIPBOARD);
  ok &= Expect(!ItGetClipboardText(clipboard,_countof(clipboard)),
               L"clear clipboard empties the clipboard");

  ItSetEditorText(editor,"one two");
  ok &= Expect(ItWaitForEditorTextEquals(editor,"one two"),
               L"editor resets for cut and paste checks");
  ItEditorSetSelection(editor,0,3);
  ItSendCommand(main,IDM_EDIT_CUT);
  ok &= Expect(ItWaitForEditorTextEquals(editor," two"),
               L"cut removes the selection");
  ok &= Expect(ItGetClipboardText(clipboard,_countof(clipboard)) &&
               wcscmp(clipboard,L"one") == 0,
               L"cut copies the removed selection");

  ItSelectAll(editor);
  ItSendCommand(main,IDM_EDIT_COPYALL);
  ok &= Expect(ItGetClipboardText(clipboard,_countof(clipboard)) &&
               wcscmp(clipboard,L" two") == 0,
               L"copy all ignores the selection and copies the document");

  ItSetEditorText(editor,"ab");
  ok &= Expect(ItWaitForEditorTextEquals(editor,"ab"),
               L"editor resets for swap without selection");
  ItSetClipboardText(L"XY");
  ItEditorSetCaret(editor,1);
  ItSendCommand(main,IDM_EDIT_SWAP);
  ok &= Expect(ItWaitForEditorTextEquals(editor,"aXYb"),
               L"swap without a selection pastes at the caret");
  ok &= Expect(ItEditorSelectionStart(editor) == 1 &&
               ItEditorSelectionEnd(editor) == 3,
               L"swap without a selection selects the pasted text");
  ok &= Expect(!ItGetClipboardText(clipboard,_countof(clipboard)),
               L"swap without a selection clears the clipboard");

  ItSetEditorText(editor,"hello world");
  ok &= Expect(ItWaitForEditorTextEquals(editor,"hello world"),
               L"editor resets for swap with selection");
  ItSetClipboardText(L"HI");
  ItEditorSetSelection(editor,0,5);
  ItSendCommand(main,IDM_EDIT_SWAP);
  ok &= Expect(ItWaitForEditorTextEquals(editor,"HI world"),
               L"swap replaces the selection with the clipboard text");
  ok &= Expect(ItEditorSelectionStart(editor) == 0 &&
               ItEditorSelectionEnd(editor) == 2,
               L"swap keeps the replacement selected");

  ItSetEditorText(editor,"abc");
  ok &= Expect(ItWaitForEditorTextEquals(editor,"abc"),
               L"editor resets for clear check");
  ItEditorSetSelection(editor,1,2);
  ItSendCommand(main,IDM_EDIT_CLEAR);
  ok &= Expect(ItWaitForEditorTextEquals(editor,"ac"),
               L"clear deletes the selected text");
  ok &= Expect(ItEditorSelectionStart(editor) == 1 &&
               ItEditorSelectionEnd(editor) == 1,
               L"clear collapses the selection");

  ok &= Expect(ItCloseApplicationDiscard(&process,main),
               L"application closes cleanly");
  ItRemoveTree(folder);
  return ItFinish();
}
