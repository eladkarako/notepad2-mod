// Undo and redo integration test.
//
// Clears the undo history after setting text, then verifies that multiple
// edits can be undone in order and redone in order.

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
        executable,_countof(executable),L"edit-undo-redo",
        "[notepad2]\r\n[Settings]\r\nSaveSettings=0\r\n")) {
    wprintf(L"FAIL: could not prepare the test application\n");
    return 1;
  }

  if (!ItStartTestApplication(folder,executable,L"-n",&process,&main,&editor)) {
    wprintf(L"FAIL: application did not start\n");
    ItRemoveTree(folder);
    return 1;
  }

  ItSetEditorText(editor,"abc");
  ok &= Expect(ItWaitForEditorTextEquals(editor,"abc"),
               L"editor accepts initial text");
  SendMessageW(editor,SCI_EMPTYUNDOBUFFER,0,0);

  ItSendCommand(main,IDM_EDIT_UNDO);
  ItSendCommand(main,IDM_EDIT_REDO);
  ok &= Expect(ItEditorTextEquals(editor,"abc"),
               L"undo and redo with an empty history are no-ops");

  ItSelectAll(editor);
  ItSendCommand(main,IDM_EDIT_CONVERTUPPERCASE);
  ok &= Expect(ItWaitForEditorTextEquals(editor,"ABC"),
               L"first edit converts the text to uppercase");
  ItEditorSetSelection(editor,0,1);
  ItSendCommand(main,IDM_EDIT_INVERTCASE);
  ok &= Expect(ItWaitForEditorTextEquals(editor,"aBC"),
               L"second edit inverts the first character");

  ItSendCommand(main,IDM_EDIT_UNDO);
  ok &= Expect(ItWaitForEditorTextEquals(editor,"ABC"),
               L"undo reverts the second edit");
  ItSendCommand(main,IDM_EDIT_UNDO);
  ok &= Expect(ItWaitForEditorTextEquals(editor,"abc"),
               L"undo reverts the first edit");
  ItSendCommand(main,IDM_EDIT_UNDO);
  ok &= Expect(ItEditorTextEquals(editor,"abc"),
               L"undo stops at the beginning of the history");

  ItSendCommand(main,IDM_EDIT_REDO);
  ok &= Expect(ItWaitForEditorTextEquals(editor,"ABC"),
               L"redo reapplies the first edit");
  ItSendCommand(main,IDM_EDIT_REDO);
  ok &= Expect(ItWaitForEditorTextEquals(editor,"aBC"),
               L"redo reapplies the second edit");
  ItSendCommand(main,IDM_EDIT_REDO);
  ok &= Expect(ItEditorTextEquals(editor,"aBC"),
               L"redo stops at the end of the history");

  ok &= Expect(ItCloseApplicationDiscard(&process,main),
               L"application closes cleanly");
  ItRemoveTree(folder);
  return ItFinish();
}
