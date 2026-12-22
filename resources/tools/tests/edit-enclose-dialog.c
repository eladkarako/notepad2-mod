// Enclose Selection dialog integration test.
//
// Wraps the selected text with text entered in the modal dialog, checks that
// the original text stays selected, verifies remembered dialog values, and
// confirms cancel leaves the document unchanged.

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "integration_test.h"
#include "resource.h"

static BOOL OpenEncloseDialog(HWND main,DWORD pid,HWND *dialog)
{
  if (!ItPostCommand(main,IDM_EDIT_ENCLOSESELECTION))
    return FALSE;
  if (!ItWaitForDialog(pid,dialog))
    return FALSE;
  return ItWaitForDialogText(*dialog,L"Enclose Selection");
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
        executable,_countof(executable),L"edit-enclose-dialog",
        "[notepad2]\r\n[Settings]\r\nSaveSettings=0\r\n")) {
    wprintf(L"FAIL: could not prepare the test application\n");
    return 1;
  }

  if (!ItStartTestApplication(folder,executable,L"-n",&process,&main,&editor)) {
    wprintf(L"FAIL: application did not start\n");
    ItRemoveTree(folder);
    return 1;
  }

  ItSetEditorText(editor,"hello world");
  ok &= Expect(ItWaitForEditorTextEquals(editor,"hello world"),
               L"editor accepts text for enclosing");
  ItEditorSetSelection(editor,6,11);

  ok &= Expect(OpenEncloseDialog(main,process.dwProcessId,&dialog),
               L"enclose selection dialog opens");
  ok &= Expect(ItSetDialogItemText(dialog,100,L"<b>"),
               L"opening text field accepts input");
  ok &= Expect(ItSetDialogItemText(dialog,101,L"</b>"),
               L"closing text field accepts input");
  ok &= Expect(ItCloseDialog(dialog,IDOK),L"enclose selection dialog accepts");
  ok &= Expect(ItWaitForEditorTextEquals(editor,"hello <b>world</b>"),
               L"enclose selection wraps the selected text");
  ok &= Expect(ItEditorSelectionStart(editor) == 9 &&
               ItEditorSelectionEnd(editor) == 14,
               L"enclose selection keeps the original text selected");

  ok &= Expect(OpenEncloseDialog(main,process.dwProcessId,&dialog),
               L"enclose selection dialog reopens");
  ok &= Expect(ItGetDialogItemText(dialog,100,prefilled,_countof(prefilled)) &&
               wcscmp(prefilled,L"<b>") == 0,
               L"opening text field is prefilled from the previous use");
  ItSetDialogItemText(dialog,100,L"[");
  ok &= Expect(ItCloseDialog(dialog,IDCANCEL),
               L"enclose selection dialog cancels");
  ok &= Expect(ItEditorTextEquals(editor,"hello <b>world</b>"),
               L"canceling enclose selection leaves the text unchanged");

  ItSetEditorText(editor,"middle");
  ok &= Expect(ItWaitForEditorTextEquals(editor,"middle"),
               L"editor accepts text for a single wrapper");
  ItEditorSetSelection(editor,1,5);
  ok &= Expect(OpenEncloseDialog(main,process.dwProcessId,&dialog),
               L"enclose dialog opens for a single wrapper");
  ItSetDialogItemText(dialog,100,L"[");
  ItSetDialogItemText(dialog,101,L"]");
  ok &= Expect(ItCloseDialog(dialog,IDOK),
               L"enclose dialog accepts a single wrapper");
  ok &= Expect(ItWaitForEditorTextEquals(editor,"m[iddl]e"),
               L"different opening and closing text is inserted correctly");
  ok &= Expect(ItEditorSelectionStart(editor) == 2 &&
               ItEditorSelectionEnd(editor) == 6,
               L"selection covers the enclosed original text");

  ok &= Expect(ItCloseApplicationDiscard(&process,main),
               L"application closes cleanly");
  ItRemoveTree(folder);
  return ItFinish();
}
