// Lexer scheme shortcut integration test.
//
// Switches the active document between the C, HTML, XML and default schemes
// through the View menu commands and checks the Scintilla lexer ids while the
// document text stays intact.

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "integration_test.h"
#include "SciLexer.h"
#include "resource.h"

static BOOL WaitForLexer(HWND editor,int expected)
{
  DWORD waited = 0;

  for (;;) {
    if ((int)SendMessageW(editor,SCI_GETLEXER,0,0) == expected)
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
  BOOL ok = TRUE;

  if (!ItFindApplicationPath(application,_countof(application))) {
    wprintf(L"SKIP: application not built (set NP2_TEST_EXE to override)\n");
    return IT_EXIT_SKIP;
  }
  if (!ItCreateTestApplication(folder,_countof(folder),
        executable,_countof(executable),L"view-lexer-scheme",
        "[notepad2]\r\n[Settings]\r\nSaveSettings=0\r\nTabWidth=2\r\n")) {
    wprintf(L"FAIL: could not prepare the test application\n");
    return 1;
  }

  if (!ItStartTestApplication(folder,executable,L"-n -s c",&process,&main,&editor)) {
    wprintf(L"FAIL: application did not start\n");
    ItRemoveTree(folder);
    return 1;
  }

  ItSetEditorText(editor,"<tag>sample</tag>");
  ok &= Expect(ItWaitForEditorTextEquals(editor,"<tag>sample</tag>"),
               L"editor accepts sample markup");
  ok &= Expect(WaitForLexer(editor,SCLEX_CPP),
               L"C scheme starts with the C++ lexer");

  ItSendCommand(main,CMD_LEXHTML);
  ok &= Expect(WaitForLexer(editor,SCLEX_HTML),
               L"HTML scheme command selects the HTML lexer");
  ItSendCommand(main,CMD_LEXXML);
  ok &= Expect(WaitForLexer(editor,SCLEX_XML),
               L"XML scheme command selects the XML lexer");
  ItSendCommand(main,CMD_LEXDEFAULT);
  ok &= Expect(WaitForLexer(editor,SCLEX_NULL),
               L"default scheme command restores the null lexer");
  ok &= Expect(ItEditorTextEquals(editor,"<tag>sample</tag>"),
               L"scheme switches keep the document intact");

  ok &= Expect(ItCloseApplicationDiscard(&process,main),
               L"application closes cleanly");
  ItRemoveTree(folder);
  return ItFinish();
}
