// Modify Lines dialog integration test.
//
// Prefixes and appends text to selected lines, verifies numbering macros and
// document line numbers, checks selection normalization, and confirms that
// cancelling leaves the document untouched.

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "integration_test.h"
#include "resource.h"

static BOOL OpenModifyLinesDialog(HWND main,DWORD pid,HWND *dialog)
{
  if (!ItPostCommand(main,IDM_EDIT_MODIFYLINES))
    return FALSE;
  if (!ItWaitForDialog(pid,dialog))
    return FALSE;
  return ItWaitForDialogText(*dialog,L"Modify Lines");
}

int wmain(void)
{
  WCHAR application[MAX_PATH];
  WCHAR folder[MAX_PATH];
  WCHAR executable[MAX_PATH_LONG];
  WCHAR prefilled[128];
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
        executable,_countof(executable),L"edit-modify-lines-dialog",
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
               L"editor accepts lines for modification");
  ItSelectAll(editor);

  ok &= Expect(OpenModifyLinesDialog(main,process.dwProcessId,&dialog),
               L"modify lines dialog opens");
  ok &= Expect(ItSetDialogItemText(dialog,100,L"L$(N): "),
               L"prefix field accepts text");
  ok &= Expect(ItSetDialogItemText(dialog,101,L";"),
               L"append field accepts text");
  ok &= Expect(ItCloseDialog(dialog,IDOK),L"modify lines dialog accepts");
  ok &= Expect(ItWaitForEditorTextEquals(editor,
                 "L1: one;\r\nL2: two;\r\nL3: three;"),
               L"prefix numbering and append are applied to all lines");

  ItSetEditorText(editor,"a\r\nb\r\nc\r\nd");
  ok &= Expect(ItWaitForEditorTextEquals(editor,"a\r\nb\r\nc\r\nd"),
               L"editor accepts lines for a partial selection");
  ItEditorSetSelection(editor,3,7);
  ok &= Expect(OpenModifyLinesDialog(main,process.dwProcessId,&dialog),
               L"modify lines dialog reopens");
  ok &= Expect(ItGetDialogItemText(dialog,100,prefilled,_countof(prefilled)) &&
               wcscmp(prefilled,L"L$(N): ") == 0,
               L"prefix field is prefilled from the previous use");
  ItSetDialogItemText(dialog,100,L"$(I)/$(N): ");
  ItSetDialogItemText(dialog,101,L" $(L)");
  ok &= Expect(ItCloseDialog(dialog,IDOK),
               L"modify lines dialog accepts partial selection");
  ok &= Expect(ItWaitForEditorTextEquals(editor,
                 "a\r\n0/1: b 2\r\n1/2: c 3\r\nd"),
               L"line numbering macros respect selected and document lines");
  ok &= Expect(ItEditorSelectionStart(editor) == 3 &&
               ItEditorSelectionEnd(editor) == 23,
               L"modify lines selects the full modified line range");

  ItSetEditorText(editor,"keep\r\nme");
  ok &= Expect(ItWaitForEditorTextEquals(editor,"keep\r\nme"),
               L"editor resets for dialog cancel");
  ItSelectAll(editor);
  ok &= Expect(OpenModifyLinesDialog(main,process.dwProcessId,&dialog),
               L"modify lines dialog opens for cancel");
  ItSetDialogItemText(dialog,100,L"> ");
  ok &= Expect(ItCloseDialog(dialog,IDCANCEL),L"modify lines dialog cancels");
  ok &= Expect(ItEditorTextEquals(editor,"keep\r\nme"),
               L"canceling modify lines leaves the text unchanged");

  ok &= Expect(ItCloseApplicationDiscard(&process,main),
               L"application closes cleanly");
  ItRemoveTree(folder);
  return ItFinish();
}
