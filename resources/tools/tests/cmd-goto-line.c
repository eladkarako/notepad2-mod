// Goto line integration test.
//
// Drives Edit > Goto: initial line value, cancel, invalid line and column
// validation, line and column landing, empty column, and column clamping to
// the end of the target line.

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "integration_test.h"
#include "resource.h"

static BOOL OpenGoto(HWND main,DWORD pid,HWND *dialog)
{
  if (!ItPostCommand(main,IDM_EDIT_GOTOLINE))
    return FALSE;
  return ItWaitForDialog(pid,dialog);
}

int wmain(void)
{
  WCHAR application[MAX_PATH];
  WCHAR folder[MAX_PATH];
  WCHAR executable[MAX_PATH_LONG];
  WCHAR value[32];
  PROCESS_INFORMATION process;
  HWND main = NULL;
  HWND editor = NULL;
  HWND dialog = NULL;
  int target;
  BOOL ok = TRUE;

  if (!ItFindApplicationPath(application,_countof(application))) {
    wprintf(L"SKIP: application not built (set NP2_TEST_EXE to override)\n");
    return IT_EXIT_SKIP;
  }
  if (!ItCreateTestApplication(folder,_countof(folder),
        executable,_countof(executable),L"cmd-goto-line",
        "[notepad2]\r\n[Settings]\r\nSaveSettings=0\r\nTabWidth=2\r\n")) {
    wprintf(L"FAIL: could not prepare the test application\n");
    return 1;
  }

  if (!ItStartTestApplication(folder,executable,L"-n",&process,&main,&editor)) {
    wprintf(L"FAIL: application did not start\n");
    ItRemoveTree(folder);
    return 1;
  }

  ItSetEditorText(editor,"one\r\ntwo\r\nthree\r\nfour");
  ok &= Expect(ItWaitForEditorTextEquals(editor,
                 "one\r\ntwo\r\nthree\r\nfour"),
               L"editor accepts four lines");
  ItEditorSetCaret(editor,7);
  ok &= Expect(ItEditorLine(editor) == 1 && ItEditorColumn(editor) == 2,
               L"caret starts on the second line");

  ok &= Expect(OpenGoto(main,process.dwProcessId,&dialog),
               L"Goto dialog opens");
  ItGetDialogItemText(dialog,100,value,_countof(value));
  ok &= Expect(wcscmp(value,L"2") == 0,
               L"Goto dialog starts with the current line number");
  ItGetDialogItemText(dialog,101,value,_countof(value));
  ok &= Expect(value[0] == L'\0',
               L"Goto dialog starts with an empty column field");
  ItSetDialogItemText(dialog,100,L"4");
  ItSetDialogItemText(dialog,101,L"3");
  ok &= Expect(ItCloseDialog(dialog,IDCANCEL),
               L"Goto dialog cancels cleanly");
  ok &= Expect(ItEditorLine(editor) == 1 && ItEditorColumn(editor) == 2,
               L"cancelling Goto leaves the caret unchanged");

  ok &= Expect(OpenGoto(main,process.dwProcessId,&dialog),
               L"Goto dialog reopens");
  ItSetDialogItemText(dialog,100,L"0");
  ItClickDialogControl(dialog,IDOK);
  Sleep(200);
  ok &= Expect(IsWindow(dialog) != FALSE,
               L"line zero keeps the Goto dialog open");
  ItSetDialogItemText(dialog,100,L"99");
  ItClickDialogControl(dialog,IDOK);
  Sleep(200);
  ok &= Expect(IsWindow(dialog) != FALSE,
               L"a line beyond the document keeps the Goto dialog open");
  ItSetDialogItemText(dialog,100,L"2");
  ItSetDialogItemText(dialog,101,L"abc");
  ItClickDialogControl(dialog,IDOK);
  Sleep(200);
  ok &= Expect(IsWindow(dialog) != FALSE,
               L"a non-numeric column keeps the Goto dialog open");
  ItSetDialogItemText(dialog,100,L"4");
  ItSetDialogItemText(dialog,101,L"3");
  ok &= Expect(ItCloseDialog(dialog,IDOK),
               L"Goto dialog accepts a valid line and column");
  ok &= Expect(ItEditorLine(editor) == 3 && ItEditorColumn(editor) == 2,
               L"Goto lands on the requested line and column");
  target = (int)SendMessageW(editor,SCI_POSITIONFROMLINE,3,0) + 2;
  ok &= Expect(ItEditorSelectionStart(editor) == target &&
               ItEditorSelectionEnd(editor) == target,
               L"Goto collapses the selection at the target position");

  ItEditorSetCaret(editor,1);
  ok &= Expect(OpenGoto(main,process.dwProcessId,&dialog),
               L"Goto dialog opens from the first line");
  ItGetDialogItemText(dialog,100,value,_countof(value));
  ok &= Expect(wcscmp(value,L"1") == 0,
               L"Goto dialog follows the moved caret");
  ItSetDialogItemText(dialog,100,L"2");
  ItSetDialogItemText(dialog,101,L"");
  ok &= Expect(ItCloseDialog(dialog,IDOK),
               L"Goto accepts a line with an empty column");
  ok &= Expect(ItEditorLine(editor) == 1 && ItEditorColumn(editor) == 0,
               L"an empty column lands at the start of the line");

  ok &= Expect(OpenGoto(main,process.dwProcessId,&dialog),
               L"Goto dialog opens for column clamping");
  ItSetDialogItemText(dialog,100,L"2");
  ItSetDialogItemText(dialog,101,L"999");
  ok &= Expect(ItCloseDialog(dialog,IDOK),
               L"Goto accepts a column beyond the line length");
  ok &= Expect(ItEditorLine(editor) == 1 && ItEditorColumn(editor) == 3,
               L"a large column clamps to the end of the line");
  target = (int)SendMessageW(editor,SCI_POSITIONFROMLINE,1,0) + 3;
  ok &= Expect(ItEditorSelectionStart(editor) == target &&
               ItEditorSelectionEnd(editor) == target,
               L"the clamped column collapses the selection at line end");

  ok &= Expect(ItCloseApplicationDiscard(&process,main),
               L"application closes cleanly");
  ItRemoveTree(folder);
  return ItFinish();
}
