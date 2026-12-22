// RTL long-line marker, selection and Goto integration test.
//
// In the mirrored RTL editor the long-line edge marker must be visually
// mirrored to the left of its LTR position. Selection and Edit > Goto keep
// working on the same document positions as in LTR, and the Goto dialog itself
// stays unmirrored like the rest of the UI.

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include "integration_test.h"
#include "resource.h"

#define SAMPLE_TEXT "alpha\r\nbeta beta\r\ngamma delta\r\n"

static int FindRedEdgeColumn(HWND editor)
{
  RECT rect;
  int width;
  int height;
  int x;
  int found = -1;
  HDC screen;
  HDC memory;
  HBITMAP bitmap;
  HGDIOBJ previous;

  if (!GetClientRect(editor,&rect))
    return -1;
  width = rect.right - rect.left;
  height = rect.bottom - rect.top;
  if (width <= 0 || height <= 0)
    return -1;

  screen = GetDC(NULL);
  if (screen == NULL)
    return -1;
  memory = CreateCompatibleDC(screen);
  bitmap = CreateCompatibleBitmap(screen,width,height);
  ReleaseDC(NULL,screen);
  if (memory == NULL || bitmap == NULL) {
    if (bitmap != NULL)
      DeleteObject(bitmap);
    if (memory != NULL)
      DeleteDC(memory);
    return -1;
  }

  previous = SelectObject(memory,bitmap);
  if (!PrintWindow(editor,memory,2))
    PrintWindow(editor,memory,0);

  for (x = 0; x < width; x++) {
    int y;
    int red = 0;
    for (y = 0; y < height; y++) {
      COLORREF colour = GetPixel(memory,x,y);
      if (GetRValue(colour) > 150 &&
          GetGValue(colour) < 100 &&
          GetBValue(colour) < 100)
        red++;
    }
    if (red > height / 4) {
      found = x;
      break;
    }
  }

  SelectObject(memory,previous);
  DeleteObject(bitmap);
  DeleteDC(memory);
  return found;
}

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
  HWND dialog = NULL;
  int ltrMarker;
  int rtlMarker;
  int editorWidth;
  BOOL ok = TRUE;

  if (!ItFindApplicationPath(application,_countof(application))) {
    wprintf(L"SKIP: application not built (set NP2_TEST_EXE to override)\n");
    return IT_EXIT_SKIP;
  }
  if (!ItCreateTestApplication(folder,_countof(folder),
        executable,_countof(executable),L"rtl-marker-goto",
        "[notepad2]\r\n[Settings]\r\nSaveSettings=0\r\nRTL=1\r\n"
        "ShowLineNumbers=1\r\nTabWidth=2\r\nMarkLongLines=1\r\n"
        "LongLinesLimit=40\r\nLongLineMode=1\r\n")) {
    wprintf(L"FAIL: could not prepare the test application\n");
    return 1;
  }

  swprintf_s(sample,_countof(sample),L"%ls\\sample.txt",folder);
  if (!ItWriteFile(sample,
        "012345678901234567890123456789012345678901234567890123456789\r\n"
        SAMPLE_TEXT,
        (DWORD)strlen("012345678901234567890123456789012345678901234567890123456789\r\n"
                      SAMPLE_TEXT))) {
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

  ok &= Expect(ItWaitForEditorLayoutRTL(editor,TRUE),
               L"RTL setting starts the editor right-to-left");
  ok &= Expect(ItWaitForEditorText(editor,"gamma delta"),
               L"sample text is loaded");

  // Make the edge marker unmistakable for the pixel scan, then capture the
  // mirrored and unmirrored positions.
  SendMessageW(editor,SCI_SETEDGEMODE,EDGE_LINE,0);
  SendMessageW(editor,SCI_SETEDGECOLUMN,40,0);
  SendMessageW(editor,SCI_SETEDGECOLOUR,RGB(255,0,0),0);
  InvalidateRect(editor,NULL,TRUE);
  UpdateWindow(editor);
  Sleep(100);

  rtlMarker = FindRedEdgeColumn(editor);
  ItSendRTLShortcut(main,editor,FALSE,FALSE);
  ok &= Expect(ItWaitForEditorLayoutRTL(editor,FALSE),
               L"Ctrl+left Shift switches the editor to left-to-right");
  SendMessageW(editor,SCI_SETEDGECOLUMN,40,0);
  SendMessageW(editor,SCI_SETEDGECOLOUR,RGB(255,0,0),0);
  InvalidateRect(editor,NULL,TRUE);
  UpdateWindow(editor);
  Sleep(100);
  ltrMarker = FindRedEdgeColumn(editor);

  {
    RECT rect;
    GetClientRect(editor,&rect);
    editorWidth = rect.right - rect.left;
  }
  ok &= Expect(ltrMarker > 0,
               L"long-line marker is visible in the LTR layout");
  ok &= Expect(rtlMarker > 0,
               L"long-line marker is visible in the RTL layout");
  ok &= Expect(ltrMarker > 0 && rtlMarker > 0 && rtlMarker < ltrMarker,
               L"RTL long-line marker is mirrored to the left of its LTR position");
  ok &= Expect(ltrMarker > 0 && rtlMarker > 0 &&
               rtlMarker == editorWidth - 1 - ltrMarker,
               L"RTL long-line marker is the exact horizontal mirror");

  ItSendRTLShortcut(main,editor,TRUE,FALSE);
  ok &= Expect(ItWaitForEditorLayoutRTL(editor,TRUE),
               L"Ctrl+right Shift restores the mirrored layout");

  // Selection uses document positions, not screen coordinates, in either
  // layout.
  ItEditorSetSelection(editor,3,20);
  ok &= Expect(ItEditorSelectionStart(editor) == 3 &&
               ItEditorSelectionEnd(editor) == 20,
               L"forward selection spans the requested positions in RTL");
  ItEditorSetSelection(editor,20,3);
  ok &= Expect(ItEditorSelectionStart(editor) == 3 &&
               ItEditorSelectionEnd(editor) == 20,
               L"reverse selection maps to the same range in RTL");
  ok &= Expect(ItEditorTextEquals(editor,"0123456789012345678901234567890123456789"
                                         "01234567890123456789\r\n"
                                         SAMPLE_TEXT),
               L"selection does not change the RTL document");

  ItPostCommand(main,IDM_EDIT_GOTOLINE);
  ok &= Expect(ItWaitForDialog(process.dwProcessId,&dialog),
               L"Edit > Goto opens its dialog in RTL");
  if (dialog != NULL) {
    ok &= Expect((GetWindowLongPtrW(dialog,GWL_EXSTYLE) & WS_EX_LAYOUTRTL) == 0,
                 L"Goto dialog stays unmirrored");
    ok &= Expect(ItSetDialogItemText(dialog,IDC_LINENUM,L"3"),
                 L"Goto line field accepts a line number");
    ok &= Expect(ItSetDialogItemText(dialog,IDC_COLNUM,L"7"),
                 L"Goto column field accepts a column number");
    ok &= Expect(ItCloseDialog(dialog,IDOK),L"Goto dialog accepts OK");
  }
  Sleep(100);
  ok &= Expect(ItEditorLine(editor) == 2,
               L"Goto lands on the requested line in RTL");
  ok &= Expect(ItEditorColumn(editor) == 6,
               L"Goto lands on the requested column in RTL");
  {
    int target = (int)SendMessageW(editor,SCI_POSITIONFROMLINE,2,0) + 6;
    ok &= Expect(ItEditorSelectionStart(editor) == target &&
                 ItEditorSelectionEnd(editor) == target,
                 L"Goto collapses the selection at the target position");
  }

  ok &= Expect(ItCloseApplicationDiscard(&process,main),
               L"application closes cleanly");
  ItRemoveTree(folder);
  return ItFinish();
}
