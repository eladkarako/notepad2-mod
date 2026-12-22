// Matching brace navigation integration test.
//
// Finds the matching bracket before and after the caret, selects through the
// matching bracket in both directions, and leaves unmatched positions alone.

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "integration_test.h"
#include "resource.h"

static int EditorCaret(HWND editor)
{
  return (int)SendMessageW(editor,SCI_GETCURRENTPOS,0,0);
}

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
        executable,_countof(executable),L"edit-brace-match",
        "[notepad2]\r\n[Settings]\r\nSaveSettings=0\r\n")) {
    wprintf(L"FAIL: could not prepare the test application\n");
    return 1;
  }

  if (!ItStartTestApplication(folder,executable,L"-n",&process,&main,&editor)) {
    wprintf(L"FAIL: application did not start\n");
    ItRemoveTree(folder);
    return 1;
  }

  ItSetEditorText(editor,"foo(bar[baz]qux)end");
  ok &= Expect(ItWaitForEditorTextEquals(editor,"foo(bar[baz]qux)end"),
               L"editor accepts nested brackets");
  {
    int openParen = 3;
    int closeParen = 15;
    int openBracket = 7;
    int closeBracket = 11;

    ItEditorSetCaret(editor,openParen);
    ItSendCommand(main,IDM_EDIT_FINDMATCHINGBRACE);
    ok &= Expect(EditorCaret(editor) == closeParen,
                 L"find matching brace jumps forward from an opening brace");

    ItEditorSetCaret(editor,closeParen + 1);
    ItSendCommand(main,IDM_EDIT_FINDMATCHINGBRACE);
    ok &= Expect(EditorCaret(editor) == openParen,
                 L"find matching brace jumps back from after a closing brace");

    ItEditorSetCaret(editor,openBracket);
    ItSendCommand(main,IDM_EDIT_FINDMATCHINGBRACE);
    ok &= Expect(EditorCaret(editor) == closeBracket,
                 L"find matching brace handles square brackets");

    ItEditorSetCaret(editor,openParen);
    ItSendCommand(main,IDM_EDIT_SELTOMATCHINGBRACE);
    ok &= Expect(ItEditorSelectionStart(editor) == openParen &&
                 ItEditorSelectionEnd(editor) == closeParen + 1,
                 L"select to matching brace selects through the closing brace");

    ItEditorSetCaret(editor,closeParen);
    ItSendCommand(main,IDM_EDIT_SELTOMATCHINGBRACE);
    ok &= Expect(ItEditorSelectionStart(editor) == openParen &&
                 ItEditorSelectionEnd(editor) == closeParen + 1,
                 L"select to matching brace works from a closing brace");

    ItEditorSetCaret(editor,1);
    ItSendCommand(main,IDM_EDIT_FINDMATCHINGBRACE);
    ok &= Expect(EditorCaret(editor) == 1,
                 L"find matching brace leaves a non-brace caret alone");

    ItEditorSetCaret(editor,openParen + 1);
    ItSendCommand(main,IDM_EDIT_FINDMATCHINGBRACE);
    ok &= Expect(EditorCaret(editor) == closeParen,
                 L"find matching brace falls back to the brace before the caret");
  }

  ItSetEditorText(editor,"foo(bar");
  ok &= Expect(ItWaitForEditorTextEquals(editor,"foo(bar"),
               L"editor accepts an unmatched brace");
  ItEditorSetCaret(editor,3);
  ItSendCommand(main,IDM_EDIT_FINDMATCHINGBRACE);
  ok &= Expect(EditorCaret(editor) == 3,
               L"find matching brace ignores an unmatched brace");

  ok &= Expect(ItCloseApplicationDiscard(&process,main),
               L"application closes cleanly");
  ItRemoveTree(folder);
  return ItFinish();
}
