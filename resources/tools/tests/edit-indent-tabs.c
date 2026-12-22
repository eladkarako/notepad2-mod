// Indent and tab conversion integration test.
//
// Uses an explicit tab width of 4 to verify indent/unindent and conversion
// between tabs and spaces, including the leading-whitespace-only variants.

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
        executable,_countof(executable),L"edit-indent-tabs",
        "[notepad2]\r\n[Settings]\r\nSaveSettings=0\r\n"
        "TabWidth=4\r\nIndentWidth=4\r\nTabsAsSpaces=0\r\n"
        "TabIndents=1\r\nBackspaceUnindents=0\r\n")) {
    wprintf(L"FAIL: could not prepare the test application\n");
    return 1;
  }

  if (!ItStartTestApplication(folder,executable,L"-n",&process,&main,&editor)) {
    wprintf(L"FAIL: application did not start\n");
    ItRemoveTree(folder);
    return 1;
  }

  ItSetEditorText(editor,"one\r\ntwo");
  ok &= Expect(ItWaitForEditorTextEquals(editor,"one\r\ntwo"),
               L"editor accepts two lines");
  ItSelectAll(editor);
  ItSendCommand(main,IDM_EDIT_INDENT);
  ok &= Expect(ItWaitForEditorTextEquals(editor,"\tone\r\n\ttwo"),
               L"indent inserts one tab with tabs enabled");

  ItSendCommand(main,IDM_EDIT_UNINDENT);
  ok &= Expect(ItWaitForEditorTextEquals(editor,"one\r\ntwo"),
               L"unindent removes the leading tab");
  ok &= Expect(ItEditorSelectionStart(editor) == 0 &&
               ItEditorSelectionEnd(editor) == 8,
               L"indent round trip keeps the selection");

  ItEditorSetCaret(editor,0);
  ItSendCommand(main,IDM_EDIT_INDENT);
  ok &= Expect(ItWaitForEditorTextEquals(editor,"\tone\r\ntwo"),
               L"indent works at the start of a single line");
  ItEditorSetCaret(editor,0);
  ItSendCommand(main,IDM_EDIT_UNINDENT);
  ok &= Expect(ItWaitForEditorTextEquals(editor,"one\r\ntwo"),
               L"unindent works on a single line");

  ItSetEditorText(editor,"\tfoo\r\n \tbar");
  ok &= Expect(ItWaitForEditorTextEquals(editor,"\tfoo\r\n \tbar"),
               L"editor accepts tabbed lines");
  ItSelectAll(editor);
  ItSendCommand(main,IDM_EDIT_CONVERTTABS);
  ok &= Expect(ItWaitForEditorTextEquals(editor,
                 "    foo\r\n    bar"),
               L"convert tabs to spaces expands tab stops");

  ItSendCommand(main,IDM_EDIT_CONVERTSPACES);
  ok &= Expect(ItWaitForEditorTextEquals(editor,"\tfoo\r\n\tbar"),
               L"convert spaces to tabs collapses alignment runs");

  ItSetEditorText(editor,"a\tb");
  ok &= Expect(ItWaitForEditorTextEquals(editor,"a\tb"),
               L"editor accepts an inline tab");
  ItSelectAll(editor);
  ItSendCommand(main,IDM_EDIT_CONVERTTABS2);
  ok &= Expect(ItWaitForEditorTextEquals(editor,"a\tb"),
               L"leading-whitespace conversion leaves inline tabs alone");
  ItSendCommand(main,IDM_EDIT_CONVERTTABS);
  ok &= Expect(ItWaitForEditorTextEquals(editor,"a   b"),
               L"full tab conversion expands inline tabs by column");

  ItSetEditorText(editor,"keep");
  ok &= Expect(ItWaitForEditorTextEquals(editor,"keep"),
               L"editor resets before selection checks");
  ItEditorSetCaret(editor,2);
  ItSendCommand(main,IDM_EDIT_CONVERTTABS);
  ItSendCommand(main,IDM_EDIT_CONVERTSPACES);
  ok &= Expect(ItEditorTextEquals(editor,"keep"),
               L"tab conversions ignore an empty selection");

  ok &= Expect(ItCloseApplicationDiscard(&process,main),
               L"application closes cleanly");
  ItRemoveTree(folder);
  return ItFinish();
}
