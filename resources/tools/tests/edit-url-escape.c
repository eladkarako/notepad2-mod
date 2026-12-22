// URL, C escape and hexadecimal conversion integration test.
//
// Verifies the text replacement helpers and that the selection is adjusted to
// the replacement text while keeping its original direction.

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
        executable,_countof(executable),L"edit-url-escape",
        "[notepad2]\r\n[Settings]\r\nSaveSettings=0\r\n")) {
    wprintf(L"FAIL: could not prepare the test application\n");
    return 1;
  }

  if (!ItStartTestApplication(folder,executable,L"-n",&process,&main,&editor)) {
    wprintf(L"FAIL: application did not start\n");
    ItRemoveTree(folder);
    return 1;
  }

  ItSetEditorText(editor,"a b&c");
  ok &= Expect(ItWaitForEditorTextEquals(editor,"a b&c"),
               L"editor accepts URL input");
  ItSelectAll(editor);
  ItSendCommand(main,IDM_EDIT_URLENCODE);
  ok &= Expect(ItWaitForEditorTextEquals(editor,"a%20b%26c"),
               L"URL encode escapes spaces and ampersands");
  ok &= Expect(ItEditorSelectionStart(editor) == 0 &&
               ItEditorSelectionEnd(editor) == 9,
               L"URL encode selects the escaped text");

  ItSendCommand(main,IDM_EDIT_URLDECODE);
  ok &= Expect(ItWaitForEditorTextEquals(editor,"a b&c"),
               L"URL decode restores the original text");
  ok &= Expect(ItEditorSelectionStart(editor) == 0 &&
               ItEditorSelectionEnd(editor) == 5,
               L"URL decode selects the unescaped text");

  ItSetEditorText(editor,"a b");
  ok &= Expect(ItWaitForEditorTextEquals(editor,"a b"),
               L"editor resets for selection direction check");
  ItEditorSetSelection(editor,3,0);
  ItSendCommand(main,IDM_EDIT_URLENCODE);
  ok &= Expect(ItWaitForEditorTextEquals(editor,"a%20b"),
               L"URL encode works with a backwards selection");
  ok &= Expect(SendMessageW(editor,SCI_GETCURRENTPOS,0,0) == 0 &&
               SendMessageW(editor,SCI_GETANCHOR,0,0) == 5,
               L"URL encode preserves the selection direction");

  ItSetEditorText(editor,"a\\b \"c\" 'd'");
  ok &= Expect(ItWaitForEditorTextEquals(editor,"a\\b \"c\" 'd'"),
               L"editor accepts C characters");
  ItSelectAll(editor);
  ItSendCommand(main,IDM_EDIT_ESCAPECCHARS);
  ok &= Expect(ItWaitForEditorTextEquals(editor,
                 "a\\\\b \\\"c\\\" \\'d\\'"),
               L"escape C characters escapes backslash and quotes");
  ItSendCommand(main,IDM_EDIT_UNESCAPECCHARS);
  ok &= Expect(ItWaitForEditorTextEquals(editor,"a\\b \"c\" 'd'"),
               L"unescape C characters restores the original text");

  ItSetEditorText(editor,"A");
  ok &= Expect(ItWaitForEditorTextEquals(editor,"A"),
               L"editor resets for character to hex");
  ItSelectAll(editor);
  ItSendCommand(main,IDM_EDIT_CHAR2HEX);
  ok &= Expect(ItWaitForEditorTextEquals(editor,"\\x41"),
               L"character to hex converts a single selection");
  ok &= Expect(ItEditorSelectionStart(editor) == 0 &&
               ItEditorSelectionEnd(editor) == 4,
               L"character to hex selects the escape sequence");

  ItSendCommand(main,IDM_EDIT_HEX2CHAR);
  ok &= Expect(ItWaitForEditorTextEquals(editor,"A"),
               L"hex to character converts a backslash x escape");
  ok &= Expect(ItEditorSelectionStart(editor) == 0 &&
               ItEditorSelectionEnd(editor) == 1,
               L"hex to character selects the decoded character");

  ItSetEditorText(editor,"\\x41");
  ok &= Expect(ItWaitForEditorTextEquals(editor,"\\x41"),
               L"editor accepts a hex escape for prefix expansion");
  ItEditorSetSelection(editor,1,4);
  ItSendCommand(main,IDM_EDIT_HEX2CHAR);
  ok &= Expect(ItWaitForEditorTextEquals(editor,"A"),
               L"hex to character consumes a preceding backslash");

  ItSetEditorText(editor,"zz");
  ok &= Expect(ItWaitForEditorTextEquals(editor,"zz"),
               L"editor accepts invalid hex input");
  ItSelectAll(editor);
  ItSendCommand(main,IDM_EDIT_HEX2CHAR);
  ok &= Expect(ItEditorTextEquals(editor,"zz"),
               L"hex to character leaves invalid input unchanged");

  ItEditorSetCaret(editor,0);
  ItSendCommand(main,IDM_EDIT_URLENCODE);
  ItSendCommand(main,IDM_EDIT_ESCAPECCHARS);
  ok &= Expect(ItEditorTextEquals(editor,"zz"),
               L"URL and C escapes ignore an empty selection");

  ok &= Expect(ItCloseApplicationDiscard(&process,main),
               L"application closes cleanly");
  ItRemoveTree(folder);
  return ItFinish();
}
