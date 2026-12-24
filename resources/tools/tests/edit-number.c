// Number increment/decrement integration test.
//
// Checks decimal zero-padded numbers, width growth, hexadecimal numbers,
// selection adjustment and no-op cases for empty or negative selections.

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
        executable,_countof(executable),L"edit-number",
        "[notepad2]\r\n[Settings]\r\nSaveSettings=0\r\nTabWidth=2\r\n")) {
    wprintf(L"FAIL: could not prepare the test application\n");
    return 1;
  }

  if (!ItStartTestApplication(folder,executable,L"-n",&process,&main,&editor)) {
    wprintf(L"FAIL: application did not start\n");
    ItRemoveTree(folder);
    return 1;
  }

  ItSetEditorText(editor,"value 0099 count 41");
  ok &= Expect(ItWaitForEditorTextEquals(editor,"value 0099 count 41"),
               L"editor accepts decimal numbers");

  ItEditorSetSelection(editor,6,10);
  ItSendCommand(main,CMD_INCREASENUM);
  ok &= Expect(ItWaitForEditorTextEquals(editor,"value 0100 count 41"),
               L"increase number preserves zero padding");
  ok &= Expect(ItEditorSelectionStart(editor) == 6 &&
               ItEditorSelectionEnd(editor) == 10,
               L"increase number keeps the number selected");
  ItSendCommand(main,CMD_DECREASENUM);
  ok &= Expect(ItWaitForEditorTextEquals(editor,"value 0099 count 41"),
               L"decrease number restores the zero-padded value");

  ItEditorSetSelection(editor,17,19);
  ItSendCommand(main,CMD_INCREASENUM);
  ok &= Expect(ItWaitForEditorTextEquals(editor,"value 0099 count 42"),
               L"increase number increments the selected value");
  ItSendCommand(main,CMD_DECREASENUM);
  ok &= Expect(ItWaitForEditorTextEquals(editor,"value 0099 count 41"),
               L"decrease number decrements the selected value");

  ItSetEditorText(editor,"n 9");
  ok &= Expect(ItWaitForEditorTextEquals(editor,"n 9"),
               L"editor resets for width growth check");
  ItEditorSetSelection(editor,2,3);
  ItSendCommand(main,CMD_INCREASENUM);
  ok &= Expect(ItWaitForEditorTextEquals(editor,"n 10"),
               L"increase number grows the replacement width");
  ok &= Expect(ItEditorSelectionStart(editor) == 2 &&
               ItEditorSelectionEnd(editor) == 4,
               L"selection follows a wider increment result");

  ItSetEditorText(editor,"hex 0x1f");
  ok &= Expect(ItWaitForEditorTextEquals(editor,"hex 0x1f"),
               L"editor resets for hexadecimal check");
  ItEditorSetSelection(editor,4,8);
  ItSendCommand(main,CMD_INCREASENUM);
  ok &= Expect(ItWaitForEditorTextEquals(editor,"hex 0x20"),
               L"increase number increments hexadecimal values");
  ItSendCommand(main,CMD_DECREASENUM);
  ok &= Expect(ItWaitForEditorTextEquals(editor,"hex 0x1f"),
               L"decrease number decrements hexadecimal values");

  ItSetEditorText(editor,"plain -5");
  ok &= Expect(ItWaitForEditorTextEquals(editor,"plain -5"),
               L"editor resets for no-op checks");
  ItEditorSetCaret(editor,0);
  ItSendCommand(main,CMD_INCREASENUM);
  ItSendCommand(main,CMD_DECREASENUM);
  ok &= Expect(ItEditorTextEquals(editor,"plain -5"),
               L"number commands ignore an empty selection");
  ItEditorSetSelection(editor,6,8);
  ItSendCommand(main,CMD_INCREASENUM);
  ok &= Expect(ItEditorTextEquals(editor,"plain -5"),
               L"increase number leaves negative numbers unchanged");

  ok &= Expect(ItCloseApplicationDiscard(&process,main),
               L"application closes cleanly");
  ItRemoveTree(folder);
  return ItFinish();
}
