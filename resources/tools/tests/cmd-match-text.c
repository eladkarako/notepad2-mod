// Command line match and goto integration test.
//
// Starts the application with -m, -m-, -mR, -mB and -g and checks the
// resulting selection and caret position.

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "integration_test.h"

static BOOL WaitForSelection(HWND editor,int start,int end)
{
  DWORD waited = 0;

  for (;;) {
    if (ItEditorSelectionStart(editor) == start &&
        ItEditorSelectionEnd(editor) == end)
      return TRUE;
    if (waited >= IT_TIMEOUT_MS)
      return FALSE;
    Sleep(50);
    waited += 50;
  }
}

static BOOL StartWithArguments(const WCHAR *folder,const WCHAR *executable,
                               const WCHAR *arguments,
                               PROCESS_INFORMATION *process,HWND *main,
                               HWND *editor)
{
  return ItStartTestApplication(folder,executable,arguments,process,main,editor);
}

int wmain(void)
{
  WCHAR application[MAX_PATH];
  WCHAR folder[MAX_PATH];
  WCHAR executable[MAX_PATH_LONG];
  WCHAR sample[MAX_PATH_LONG];
  WCHAR sample2[MAX_PATH_LONG];
  WCHAR sample3[MAX_PATH_LONG];
  WCHAR arguments[MAX_PATH_LONG];
  PROCESS_INFORMATION process;
  HWND main = NULL;
  HWND editor = NULL;
  BOOL ok = TRUE;

  if (!ItFindApplicationPath(application,_countof(application))) {
    wprintf(L"SKIP: application not built (set NP2_TEST_EXE to override)\n");
    return IT_EXIT_SKIP;
  }
  if (!ItCreateTestApplication(folder,_countof(folder),
        executable,_countof(executable),L"cmd-match-text",
        "[notepad2]\r\n[Settings]\r\nSaveSettings=0\r\nTabWidth=2\r\n")) {
    wprintf(L"FAIL: could not prepare the test application\n");
    return 1;
  }
  swprintf_s(sample,_countof(sample),L"%ls\\sample.txt",folder);
  swprintf_s(sample2,_countof(sample2),L"%ls\\sample2.txt",folder);
  swprintf_s(sample3,_countof(sample3),L"%ls\\sample3.txt",folder);
  if (!ItWriteText(sample,"apple one\r\nbanana\r\napple two\r\n") ||
      !ItWriteText(sample2,"item 123\r\nitem abc\r\n") ||
      !ItWriteText(sample3,"line1\r\nline2\r\n")) {
    wprintf(L"FAIL: could not write the sample files\n");
    ItRemoveTree(folder);
    return 1;
  }

  // Forward match from the start of the document.
  swprintf_s(arguments,_countof(arguments),L"-n -m \"apple\" \"%ls\"",sample);
  ok &= Expect(StartWithArguments(folder,executable,arguments,&process,&main,&editor),
               L"application starts with a forward match");
  ok &= Expect(ItWaitForEditorTextEquals(editor,
                 "apple one\r\nbanana\r\napple two\r\n"),
               L"forward match document is loaded");
  ok &= Expect(WaitForSelection(editor,0,5),
               L"-m selects the first forward match");
  ok &= Expect(ItCloseApplication(&process,main),
               L"forward match application closes cleanly");

  // Backward match from the end of the document.
  swprintf_s(arguments,_countof(arguments),L"-n -m- \"apple\" \"%ls\"",sample);
  ok &= Expect(StartWithArguments(folder,executable,arguments,&process,&main,&editor),
               L"application starts with a backward match");
  ok &= Expect(ItWaitForEditorTextEquals(editor,
                 "apple one\r\nbanana\r\napple two\r\n"),
               L"backward match document is loaded");
  ok &= Expect(WaitForSelection(editor,19,24),
               L"-m- selects the last backward match");
  ok &= Expect(ItCloseApplication(&process,main),
               L"backward match application closes cleanly");

  // Goto position alone.
  swprintf_s(arguments,_countof(arguments),L"-n -g 2,3 \"%ls\"",sample);
  ok &= Expect(StartWithArguments(folder,executable,arguments,&process,&main,&editor),
               L"application starts with a goto position");
  ok &= Expect(ItWaitForEditorTextEquals(editor,
                 "apple one\r\nbanana\r\napple two\r\n"),
               L"goto position document is loaded");
  ok &= Expect(ItEditorLine(editor) == 1 && ItEditorColumn(editor) == 2,
               L"-g jumps to the requested line and column");
  ok &= Expect(ItEditorSelectionStart(editor) == 13 &&
               ItEditorSelectionEnd(editor) == 13,
               L"-g collapses the selection at the requested position");
  ok &= Expect(ItCloseApplication(&process,main),
               L"goto position application closes cleanly");

  // Match starts from the goto position.
  swprintf_s(arguments,_countof(arguments),
             L"-n -g 2,1 -m \"apple\" \"%ls\"",sample);
  ok &= Expect(StartWithArguments(folder,executable,arguments,&process,&main,&editor),
               L"application starts with goto and match");
  ok &= Expect(ItWaitForEditorTextEquals(editor,
                 "apple one\r\nbanana\r\napple two\r\n"),
               L"goto and match document is loaded");
  ok &= Expect(WaitForSelection(editor,19,24),
               L"-m searches forward from the -g position");
  ok &= Expect(ItCloseApplication(&process,main),
               L"goto and match application closes cleanly");

  // Regular expression match.
  swprintf_s(arguments,_countof(arguments),
             L"-n -mR \"item [0-9]+\" \"%ls\"",sample2);
  ok &= Expect(StartWithArguments(folder,executable,arguments,&process,&main,&editor),
               L"application starts with a regular expression match");
  ok &= Expect(ItWaitForEditorTextEquals(editor,
                 "item 123\r\nitem abc\r\n"),
               L"regular expression document is loaded");
  ok &= Expect(WaitForSelection(editor,0,8),
               L"-mR selects the regular expression match");
  ok &= Expect(ItCloseApplication(&process,main),
               L"regular expression application closes cleanly");

  // Backslash transformed match.
  swprintf_s(arguments,_countof(arguments),
             L"-n -mB \"line1\\r\\nline2\" \"%ls\"",sample3);
  ok &= Expect(StartWithArguments(folder,executable,arguments,&process,&main,&editor),
               L"application starts with a backslash transformed match");
  ok &= Expect(ItWaitForEditorTextEquals(editor,
                 "line1\r\nline2\r\n"),
               L"backslash transformed document is loaded");
  ok &= Expect(WaitForSelection(editor,0,12),
               L"-mB transforms escapes and selects across the line ending");
  ok &= Expect(ItCloseApplication(&process,main),
               L"backslash transformed application closes cleanly");

  ItRemoveTree(folder);
  return ItFinish();
}
