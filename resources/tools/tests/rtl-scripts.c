// RTL script integration test.
//
// Loads a UTF-8 document with Hebrew and Arabic text, including combining
// marks, and checks that switching the editor between RTL and LTR does not
// change the document, its encoding, or its line structure.

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "integration_test.h"

#define SCRIPT_HEBREW L"\x05E9\x05B8\x05C1\x05DC\x05D5\x05B9\x05DD"
#define SCRIPT_ARABIC L"\x0627\x0644\x0639\x064E\x0631\x064E\x0628\x0650\x064A\x064E\x0651\x0629"
#define SCRIPT_TEXT SCRIPT_HEBREW L" " SCRIPT_ARABIC L"\r\n" \
                    SCRIPT_ARABIC L" " SCRIPT_HEBREW L"\r\n"

int wmain(void)
{
  WCHAR application[MAX_PATH];
  WCHAR folder[MAX_PATH];
  WCHAR executable[MAX_PATH_LONG];
  WCHAR sample[MAX_PATH_LONG];
  WCHAR arguments[MAX_PATH_LONG];
  PROCESS_INFORMATION process;
  HWND main = NULL;
  HWND editor = NULL;
  int length;
  BOOL ok = TRUE;

  if (!ItFindApplicationPath(application,_countof(application))) {
    wprintf(L"SKIP: application not built (set NP2_TEST_EXE to override)\n");
    return IT_EXIT_SKIP;
  }
  if (!ItCreateTestApplication(folder,_countof(folder),
        executable,_countof(executable),L"rtl-scripts",
        "[notepad2]\r\n[Settings]\r\nSaveSettings=0\r\nRTL=1\r\n"
        "ShowLineNumbers=1\r\nTabWidth=2\r\n")) {
    wprintf(L"FAIL: could not prepare the test application\n");
    return 1;
  }

  swprintf_s(sample,_countof(sample),L"%ls\\scripts.txt",folder);
  if (!ItWriteUtf8File(sample,SCRIPT_TEXT,TRUE)) {
    wprintf(L"FAIL: could not write the sample file\n");
    ItRemoveTree(folder);
    return 1;
  }

  swprintf_s(arguments,_countof(arguments),L"-n \"%ls\"",sample);
  if (!ItStartTestApplication(folder,executable,arguments,&process,&main,&editor)) {
    wprintf(L"FAIL: application did not start\n");
    ItRemoveTree(folder);
    return 1;
  }

  ok &= Expect(ItWaitForEditorTextContainsW(editor,SCRIPT_HEBREW),
               L"Hebrew text with combining marks is loaded");
  ok &= Expect(ItEditorTextContainsW(editor,SCRIPT_ARABIC),
               L"Arabic text with combining marks is loaded");
  ok &= Expect(ItEditorCodepage(editor) == SC_CP_UTF8,
               L"document uses the UTF-8 code page");
  ok &= Expect((int)SendMessageW(editor,SCI_GETLINECOUNT,0,0) == 3,
               L"document keeps its line structure");
  ok &= Expect(ItEditorTextEqualsW(editor,SCRIPT_TEXT),
               L"document text round-trips exactly");
  length = ItEditorLength(editor);

  ItSendRTLShortcut(main,editor,FALSE,FALSE);
  ok &= Expect(ItWaitForEditorLayoutRTL(editor,FALSE),
               L"editor switches to left-to-right");
  ok &= Expect(ItEditorTextEqualsW(editor,SCRIPT_TEXT),
               L"Hebrew and Arabic text survive the LTR switch");
  ok &= Expect(ItEditorCodepage(editor) == SC_CP_UTF8,
               L"UTF-8 code page survives the LTR switch");

  ItSendRTLShortcut(main,editor,TRUE,FALSE);
  ok &= Expect(ItWaitForEditorLayoutRTL(editor,TRUE),
               L"editor switches back to right-to-left");
  ok &= Expect(ItEditorTextEqualsW(editor,SCRIPT_TEXT),
               L"Hebrew and Arabic text survive the RTL switch");
  ok &= Expect(ItEditorLength(editor) == length,
               L"document length is unchanged by the layout switches");
  ok &= Expect((int)SendMessageW(editor,SCI_GETLINECOUNT,0,0) == 3,
               L"line structure is unchanged by the layout switches");

  ok &= Expect(ItCloseApplication(&process,main),L"application closes cleanly");
  ItRemoveTree(folder);
  return ItFinish();
}
