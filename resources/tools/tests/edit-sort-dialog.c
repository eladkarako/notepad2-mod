// Sort Lines dialog integration test.
//
// Opens the modal sort dialog, verifies default and dependent control states,
// cancels without changes, and sorts in ascending, descending, case-insensitive
// and duplicate-handling modes.

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "integration_test.h"
#include "resource.h"

static BOOL OpenSortDialog(HWND main,DWORD pid,HWND *dialog)
{
  if (!ItPostCommand(main,IDM_EDIT_SORTLINES))
    return FALSE;
  if (!ItWaitForDialog(pid,dialog))
    return FALSE;
  return ItWaitForDialogText(*dialog,L"Sort Lines");
}

static BOOL IsDialogControlChecked(HWND dialog,int control)
{
  return SendMessageW(GetDlgItem(dialog,control),BM_GETCHECK,0,0) == BST_CHECKED;
}

int wmain(void)
{
  WCHAR application[MAX_PATH];
  WCHAR folder[MAX_PATH];
  WCHAR executable[MAX_PATH_LONG];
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
        executable,_countof(executable),L"edit-sort-dialog",
        "[notepad2]\r\n[Settings]\r\nSaveSettings=0\r\n")) {
    wprintf(L"FAIL: could not prepare the test application\n");
    return 1;
  }

  if (!ItStartTestApplication(folder,executable,L"-n",&process,&main,&editor)) {
    wprintf(L"FAIL: application did not start\n");
    ItRemoveTree(folder);
    return 1;
  }

  ItSetEditorText(editor,"banana\r\napple\r\nCherry\r\napple");
  ok &= Expect(ItWaitForEditorTextEquals(editor,
                 "banana\r\napple\r\nCherry\r\napple"),
               L"editor accepts lines for sorting");
  ItSelectAll(editor);

  ok &= Expect(OpenSortDialog(main,process.dwProcessId,&dialog),
               L"sort dialog opens");
  ok &= Expect(IsDialogControlChecked(dialog,100),
               L"ascending sort is selected by default");
  ok &= Expect(!IsDialogControlChecked(dialog,101) &&
               !IsDialogControlChecked(dialog,102),
               L"other sort priorities start unselected");
  ok &= Expect(!IsWindowEnabled(GetDlgItem(dialog,108)),
               L"column sort is disabled without a rectangular selection");

  ok &= Expect(ItClickDialogControl(dialog,102),
               L"shuffle radio can be clicked");
  ok &= Expect(!IsWindowEnabled(GetDlgItem(dialog,103)) &&
               !IsWindowEnabled(GetDlgItem(dialog,104)) &&
               !IsWindowEnabled(GetDlgItem(dialog,106)),
               L"shuffle disables duplicate and comparison options");
  ok &= Expect(ItClickDialogControl(dialog,100),
               L"ascending radio can be clicked again");
  ok &= Expect(IsWindowEnabled(GetDlgItem(dialog,103)) &&
               IsWindowEnabled(GetDlgItem(dialog,104)) &&
               IsWindowEnabled(GetDlgItem(dialog,106)),
               L"ascending re-enables comparison options");

  ok &= Expect(ItCloseDialog(dialog,IDCANCEL),L"sort dialog cancels");
  ok &= Expect(ItEditorTextEquals(editor,
                 "banana\r\napple\r\nCherry\r\napple"),
               L"canceling the sort dialog leaves the text unchanged");

  ok &= Expect(OpenSortDialog(main,process.dwProcessId,&dialog),
               L"sort dialog reopens");
  ok &= Expect(ItCloseDialog(dialog,IDOK),L"sort dialog accepts ascending");
  ok &= Expect(ItWaitForEditorTextEquals(editor,
                 "Cherry\r\napple\r\napple\r\nbanana\r\n"),
               L"ascending sort orders lines case-sensitively");
  ok &= Expect(ItEditorSelectionStart(editor) == 0 &&
               ItEditorSelectionEnd(editor) == 33,
               L"sort selects the sorted lines");

  ItSetEditorText(editor,"a\r\nc\r\nb");
  ok &= Expect(ItWaitForEditorTextEquals(editor,"a\r\nc\r\nb"),
               L"editor resets for descending sort");
  ItSelectAll(editor);
  ok &= Expect(OpenSortDialog(main,process.dwProcessId,&dialog),
               L"sort dialog opens for descending sort");
  ok &= Expect(ItClickDialogControl(dialog,101),
               L"descending radio is clicked");
  ok &= Expect(IsDialogControlChecked(dialog,101),
               L"descending radio becomes selected");
  ok &= Expect(ItCloseDialog(dialog,IDOK),L"sort dialog accepts descending");
  ok &= Expect(ItWaitForEditorTextEquals(editor,"c\r\nb\r\na\r\n"),
               L"descending sort reverses the order");

  ItSetEditorText(editor,"a\r\nb\r\na\r\nc");
  ok &= Expect(ItWaitForEditorTextEquals(editor,"a\r\nb\r\na\r\nc"),
               L"editor resets for duplicate merge");
  ItSelectAll(editor);
  ok &= Expect(OpenSortDialog(main,process.dwProcessId,&dialog),
               L"sort dialog opens for duplicate merge");
  ItSetDialogCheck(dialog,103,TRUE);
  ok &= Expect(ItCloseDialog(dialog,IDOK),
               L"sort dialog accepts merge duplicates");
  ok &= Expect(ItWaitForEditorTextEquals(editor,"a\r\nb\r\nc\r\n"),
               L"merge duplicates keeps one copy of each line");

  ItSetEditorText(editor,"a\r\nb\r\na\r\nc");
  ok &= Expect(ItWaitForEditorTextEquals(editor,"a\r\nb\r\na\r\nc"),
               L"editor resets for remove duplicates dialog state");
  ItSelectAll(editor);
  ok &= Expect(OpenSortDialog(main,process.dwProcessId,&dialog),
               L"sort dialog opens for remove duplicates");
  ok &= Expect(ItClickDialogControl(dialog,104),
               L"remove duplicates checkbox is clicked");
  ok &= Expect(!IsWindowEnabled(GetDlgItem(dialog,103)),
               L"remove duplicates disables merge duplicates");
  ok &= Expect(ItCloseDialog(dialog,IDOK),
               L"sort dialog accepts remove duplicates");
  ok &= Expect(ItWaitForEditorTextEquals(editor,"b\r\nc\r\n"),
               L"remove duplicates drops duplicated lines");

  ItSetEditorText(editor,"a\r\nb\r\na\r\nc");
  ok &= Expect(ItWaitForEditorTextEquals(editor,"a\r\nb\r\na\r\nc"),
               L"editor resets for remove unique lines");
  ItSelectAll(editor);
  ok &= Expect(OpenSortDialog(main,process.dwProcessId,&dialog),
               L"sort dialog opens for remove unique lines");
  ItSetDialogCheck(dialog,105,TRUE);
  ok &= Expect(ItCloseDialog(dialog,IDOK),
               L"sort dialog accepts remove unique lines");
  ok &= Expect(ItWaitForEditorTextEquals(editor,"a\r\na\r\n"),
               L"remove unique lines keeps only duplicated lines");

  ItSetEditorText(editor,"a\r\nB\r\nc");
  ok &= Expect(ItWaitForEditorTextEquals(editor,"a\r\nB\r\nc"),
               L"editor resets for case-insensitive sort");
  ItSelectAll(editor);
  ok &= Expect(OpenSortDialog(main,process.dwProcessId,&dialog),
               L"sort dialog opens for case-insensitive sort");
  ItSetDialogCheck(dialog,106,TRUE);
  ok &= Expect(ItCloseDialog(dialog,IDOK),
               L"sort dialog accepts case-insensitive sort");
  ok &= Expect(ItWaitForEditorTextEquals(editor,"a\r\nB\r\nc\r\n"),
               L"case-insensitive sort ignores letter case");

  ok &= Expect(ItCloseApplicationDiscard(&process,main),
               L"application closes cleanly");
  ItRemoveTree(folder);
  return ItFinish();
}
