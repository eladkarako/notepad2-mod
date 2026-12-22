// RTL layout integration test.
//
// Checks the mirrored editor layout used for right-to-left text: the editor
// window carries WS_EX_LAYOUTRTL, its device context reports LAYOUT_RTL (which
// also mirrors the non-client scrollbars), the line-number margin stays
// visible, and the main window is not mirrored. Toggling back to LTR restores
// the plain layout without losing the document.

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "integration_test.h"

#define RTL_SAMPLE L"\x05E9\x05DC\x05D5\x05DD \x05E2\x05D5\x05DC\x05DD\r\n" \
                   L"\x0627\x0644\x0639\x0631\x0628\x064A\x0629\r\n"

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
  HDC dc;
  DWORD layout;
  BOOL ok = TRUE;

  if (!ItFindApplicationPath(application,_countof(application))) {
    wprintf(L"SKIP: application not built (set NP2_TEST_EXE to override)\n");
    return IT_EXIT_SKIP;
  }
  if (!ItCreateTestApplication(folder,_countof(folder),
        executable,_countof(executable),L"rtl-layout",
        "[notepad2]\r\n[Settings]\r\nSaveSettings=0\r\nRTL=1\r\n"
        "ShowLineNumbers=1\r\nTabWidth=2\r\n")) {
    wprintf(L"FAIL: could not prepare the test application\n");
    return 1;
  }

  swprintf_s(sample,_countof(sample),L"%ls\\rtl-sample.txt",folder);
  if (!ItWriteUtf8File(sample,RTL_SAMPLE,TRUE)) {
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

  ok &= Expect(ItWaitForEditorTextContainsW(editor,L"\x05E9\x05DC\x05D5\x05DD"),
               L"Hebrew text is loaded");
  ok &= Expect(ItWaitForEditorLayoutRTL(editor,TRUE),
               L"editor is mirrored for RTL text");
  ok &= Expect((GetWindowLongPtrW(main,GWL_EXSTYLE) & WS_EX_LAYOUTRTL) == 0,
               L"main window is not mirrored");
  ok &= Expect((int)SendMessageW(editor,SCI_GETMARGINWIDTHN,0,0) > 0,
               L"line-number margin stays visible");

  dc = GetDC(editor);
  layout = (dc != NULL) ? GetLayout(dc) : 0;
  if (dc != NULL)
    ReleaseDC(editor,dc);
  ok &= Expect((layout & LAYOUT_RTL) != 0,
               L"editor device context is mirrored, including its scrollbars");

  ItSendRTLShortcut(main,editor,FALSE,FALSE);
  ok &= Expect(ItWaitForEditorLayoutRTL(editor,FALSE),
               L"Ctrl+left Shift restores the plain layout");

  dc = GetDC(editor);
  layout = (dc != NULL) ? GetLayout(dc) : LAYOUT_RTL;
  if (dc != NULL)
    ReleaseDC(editor,dc);
  ok &= Expect((layout & LAYOUT_RTL) == 0,
               L"editor device context is no longer mirrored");

  ok &= Expect((int)SendMessageW(editor,SCI_GETMARGINWIDTHN,0,0) > 0,
               L"line-number margin remains visible after the switch");
  ok &= Expect(ItEditorTextContainsW(editor,L"\x0627\x0644\x0639\x0631\x0628\x064A\x0629"),
               L"Arabic text is intact after switching to LTR");

  ItSendRTLShortcut(main,editor,TRUE,FALSE);
  ok &= Expect(ItWaitForEditorLayoutRTL(editor,TRUE),
               L"Ctrl+right Shift restores the mirrored layout");
  ok &= Expect(ItEditorTextContainsW(editor,L"\x05E9\x05DC\x05D5\x05DD"),
               L"Hebrew text is intact after switching back to RTL");

  ok &= Expect(ItCloseApplication(&process,main),L"application closes cleanly");
  ItRemoveTree(folder);
  return ItFinish();
}
