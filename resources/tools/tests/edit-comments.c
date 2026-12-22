// Comment toggling integration test.
//
// Line and stream comment commands depend on the active lexer. Tests the C
// lexer, a Python lexer and the default text lexer where commands are
// unsupported.

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "integration_test.h"
#include "SciLexer.h"
#include "resource.h"

static BOOL StartWithScheme(const WCHAR *folder,const WCHAR *executable,
                            const WCHAR *arguments,PROCESS_INFORMATION *process,
                            HWND *main,HWND *editor)
{
  return ItStartTestApplication(folder,executable,arguments,process,main,editor);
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
        executable,_countof(executable),L"edit-comments",
        "[notepad2]\r\n[Settings]\r\nSaveSettings=0\r\n")) {
    wprintf(L"FAIL: could not prepare the test application\n");
    return 1;
  }

  if (!StartWithScheme(folder,executable,L"-n -s c",&process,&main,&editor)) {
    wprintf(L"FAIL: application did not start\n");
    ItRemoveTree(folder);
    return 1;
  }

  ItSetEditorText(editor,"one\r\ntwo\r\nthree");
  ok &= Expect(ItWaitForEditorTextEquals(editor,"one\r\ntwo\r\nthree"),
               L"editor accepts lines for line comments");
  ok &= Expect(SendMessageW(editor,SCI_GETLEXER,0,0) == SCLEX_CPP,
               L"C scheme selects the C++ lexer");
  ItSelectAll(editor);
  ItSendCommand(main,IDM_EDIT_LINECOMMENT);
  ok &= Expect(ItWaitForEditorTextEquals(editor,
                 "//one\r\n//two\r\n//three"),
               L"line comment prefixes the selected lines");
  ItSendCommand(main,IDM_EDIT_LINECOMMENT);
  ok &= Expect(ItWaitForEditorTextEquals(editor,"one\r\ntwo\r\nthree"),
               L"line comment toggles the prefix off again");

  ItSetEditorText(editor,"  one\r\n  two");
  ok &= Expect(ItWaitForEditorTextEquals(editor,"  one\r\n  two"),
               L"editor accepts indented lines");
  ItSelectAll(editor);
  ItSendCommand(main,IDM_EDIT_LINECOMMENT);
  ok &= Expect(ItWaitForEditorTextEquals(editor,"  //one\r\n  //two"),
               L"line comment preserves indentation");
  ItSendCommand(main,IDM_EDIT_LINECOMMENT);
  ok &= Expect(ItWaitForEditorTextEquals(editor,"  one\r\n  two"),
               L"indented line comment toggles off");

  ItSetEditorText(editor,"a hello b");
  ok &= Expect(ItWaitForEditorTextEquals(editor,"a hello b"),
               L"editor accepts text for stream comments");
  ItEditorSetSelection(editor,2,7);
  ItSendCommand(main,IDM_EDIT_STREAMCOMMENT);
  ok &= Expect(ItWaitForEditorTextEquals(editor,"a /*hello*/ b"),
               L"stream comment encloses the selected text");
  ok &= Expect(ItEditorSelectionStart(editor) == 4 &&
               ItEditorSelectionEnd(editor) == 9,
               L"stream comment keeps the original text selected");

  ok &= Expect(ItCloseApplicationDiscard(&process,main),
               L"C lexer application closes cleanly");

  if (!StartWithScheme(folder,executable,L"-n -s py",&process,&main,&editor)) {
    wprintf(L"FAIL: Python scheme application did not start\n");
    ItRemoveTree(folder);
    return 1;
  }

  ItSetEditorText(editor,"x = 1\r\ny = 2");
  ok &= Expect(ItWaitForEditorTextEquals(editor,"x = 1\r\ny = 2"),
               L"editor accepts Python text");
  ok &= Expect(SendMessageW(editor,SCI_GETLEXER,0,0) == SCLEX_PYTHON,
               L"Python scheme selects the Python lexer");
  ItSelectAll(editor);
  ItSendCommand(main,IDM_EDIT_LINECOMMENT);
  ok &= Expect(ItWaitForEditorTextEquals(editor,"#x = 1\r\n#y = 2"),
               L"Python line comment inserts a hash at line start");
  ItSendCommand(main,IDM_EDIT_LINECOMMENT);
  ok &= Expect(ItWaitForEditorTextEquals(editor,"x = 1\r\ny = 2"),
               L"Python line comment toggles off");

  ok &= Expect(ItCloseApplicationDiscard(&process,main),
               L"Python lexer application closes cleanly");

  if (!StartWithScheme(folder,executable,L"-n",&process,&main,&editor)) {
    wprintf(L"FAIL: default application did not start\n");
    ItRemoveTree(folder);
    return 1;
  }

  ItSetEditorText(editor,"plain text");
  ok &= Expect(ItWaitForEditorTextEquals(editor,"plain text"),
               L"editor accepts default text");
  ok &= Expect(SendMessageW(editor,SCI_GETLEXER,0,0) == SCLEX_NULL,
               L"default scheme selects the null lexer");
  ItSelectAll(editor);
  ItSendCommand(main,IDM_EDIT_LINECOMMENT);
  ItSendCommand(main,IDM_EDIT_STREAMCOMMENT);
  ok &= Expect(ItEditorTextEquals(editor,"plain text"),
               L"comment commands do nothing without a comment lexer");

  ok &= Expect(ItCloseApplicationDiscard(&process,main),
               L"default application closes cleanly");
  ItRemoveTree(folder);
  return ItFinish();
}
