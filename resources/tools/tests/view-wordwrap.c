// Word wrap integration test.
//
// Toggles word wrap, edits the Word Wrap Settings dialog, and checks that the
// chosen wrap mode, indentation and visual indicators are applied to the
// editor and remembered when the dialog is reopened.

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "integration_test.h"
#include "resource.h"

static int ComboSelection(HWND dialog,int control)
{
  return (int)SendMessageW(GetDlgItem(dialog,control),CB_GETCURSEL,0,0);
}

static LRESULT SetComboSelection(HWND dialog,int control,int index)
{
  return SendMessageW(GetDlgItem(dialog,control),CB_SETCURSEL,
                      (WPARAM)index,0);
}

static BOOL WaitForWrapMode(HWND editor,int mode)
{
  DWORD waited = 0;

  for (;;) {
    if (ItEditorWrapMode(editor) == mode)
      return TRUE;
    if (waited >= IT_TIMEOUT_MS)
      return FALSE;
    Sleep(50);
    waited += 50;
  }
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
        executable,_countof(executable),L"view-wordwrap",
        "[notepad2]\r\n[Settings]\r\nSaveSettings=0\r\n"
        "WordWrap=0\r\nWordWrapMode=0\r\nWordWrapIndent=0\r\n"
        "WordWrapSymbols=22\r\nShowWordWrapSymbols=0\r\nTabWidth=2\r\n")) {
    wprintf(L"FAIL: could not prepare the test application\n");
    return 1;
  }

  if (!ItStartTestApplication(folder,executable,L"-n",&process,&main,&editor)) {
    wprintf(L"FAIL: application did not start\n");
    ItRemoveTree(folder);
    return 1;
  }

  ItSetEditorText(editor,
    "word wrap sample text that is long enough to wrap at any window width\r\n");
  ok &= Expect(ItWaitForEditorTextEquals(editor,
                 "word wrap sample text that is long enough to wrap at any window width\r\n"),
               L"editor accepts sample text");

  ok &= Expect(ItEditorWrapMode(editor) == SC_WRAP_NONE,
               L"word wrap starts disabled");

  ItSendCommand(main,IDM_VIEW_WORDWRAP);
  ok &= Expect(WaitForWrapMode(editor,SC_WRAP_WORD),
               L"Word Wrap enables word wrapping");

  ItSendCommand(main,IDM_VIEW_WORDWRAP);
  ok &= Expect(WaitForWrapMode(editor,SC_WRAP_NONE),
               L"Word Wrap toggles back to no wrapping");

  ok &= Expect(ItPostCommand(main,IDM_VIEW_WORDWRAPSETTINGS),
               L"Word Wrap Settings command is posted");
  ok &= Expect(ItWaitForDialog(process.dwProcessId,&dialog),
               L"Word Wrap Settings dialog opens");
  if (dialog != NULL) {
    ok &= Expect(ItWaitForDialogText(dialog,L"Word Wrap Settings"),
                 L"dialog shows its title");
    ok &= Expect(ComboSelection(dialog,100) == 0,
                 L"indent starts at the configured default");
    ok &= Expect(ComboSelection(dialog,101) == 0,
                 L"wrap end indicator starts disabled");
    ok &= Expect(ComboSelection(dialog,102) == 0,
                 L"wrap start indicator starts disabled");
    ok &= Expect(ComboSelection(dialog,103) == 0,
                 L"wrap mode starts as whole words");

    ok &= Expect(SetComboSelection(dialog,100,2) == 2,
                 L"indent combo selects two-character indent");
    ok &= Expect(SetComboSelection(dialog,101,1) == 1,
                 L"wrap end indicator selects by-text placement");
    ok &= Expect(SetComboSelection(dialog,102,2) == 2,
                 L"wrap start indicator selects border placement");
    ok &= Expect(SetComboSelection(dialog,103,1) == 1,
                 L"wrap mode selects wrapping between glyphs");
    ok &= Expect(ItCloseDialog(dialog,IDOK),
                 L"dialog accepts the word wrap settings");
  }

  ok &= Expect((int)SendMessageW(editor,SCI_GETWRAPSTARTINDENT,0,0) == 2,
               L"wrap start indent changes to two characters");
  ok &= Expect((int)SendMessageW(editor,SCI_GETWRAPINDENTMODE,0,0) ==
               SC_WRAPINDENT_FIXED,
               L"wrap indentation uses fixed mode");
  ok &= Expect((int)SendMessageW(editor,SCI_GETWRAPVISUALFLAGS,0,0) ==
               (SC_WRAPVISUALFLAG_END | SC_WRAPVISUALFLAG_START),
               L"both wrap indicators are enabled");
  ok &= Expect((int)SendMessageW(editor,SCI_GETWRAPVISUALFLAGSLOCATION,0,0) ==
               SC_WRAPVISUALFLAGLOC_END_BY_TEXT,
               L"only the end indicator is placed by text");

  ItSendCommand(main,IDM_VIEW_WORDWRAP);
  ok &= Expect(WaitForWrapMode(editor,SC_WRAP_CHAR),
               L"Word Wrap uses the configured character wrapping mode");
  ItSendCommand(main,IDM_VIEW_WORDWRAP);
  ok &= Expect(WaitForWrapMode(editor,SC_WRAP_NONE),
               L"Word Wrap still toggles off");
  ItSendCommand(main,IDM_VIEW_WORDWRAP);
  ok &= Expect(WaitForWrapMode(editor,SC_WRAP_CHAR),
               L"Word Wrap restores character wrapping");

  ok &= Expect(ItPostCommand(main,IDM_VIEW_WORDWRAPSETTINGS),
               L"Word Wrap Settings reopens");
  ok &= Expect(ItWaitForDialog(process.dwProcessId,&dialog),
               L"reopened Word Wrap Settings dialog is available");
  if (dialog != NULL) {
    ok &= Expect(ComboSelection(dialog,100) == 2 &&
                 ComboSelection(dialog,101) == 1 &&
                 ComboSelection(dialog,102) == 2 &&
                 ComboSelection(dialog,103) == 1,
                 L"dialog remembers every edited selection");
    ok &= Expect(ItCloseDialog(dialog,IDCANCEL),
                 L"reopened dialog cancels cleanly");
  }

  ok &= Expect(ItEditorTextEquals(editor,
                 "word wrap sample text that is long enough to wrap at any window width\r\n"),
               L"document text is preserved across wrap settings");

  ok &= Expect(ItCloseApplicationDiscard(&process,main),
               L"application closes cleanly");
  ItRemoveTree(folder);
  return ItFinish();
}
