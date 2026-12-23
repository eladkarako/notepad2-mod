// Display toggle integration test.
//
// Toggles whitespace, line ending, indentation guide, current line, numbering,
// selection margin and brace matching display options in the real editor and
// checks both the Scintilla state and the menu check marks.

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "integration_test.h"
#include "resource.h"

static BOOL MenuChecked(HWND main,UINT command)
{
  UINT state;

  SendMessageTimeoutW(main,WM_INITMENU,(WPARAM)GetMenu(main),0,
                      SMTO_ABORTIFHUNG,IT_TIMEOUT_MS,NULL);
  state = ItMenuCommandState(main,command);
  return state != 0xFFFFFFFF && (state & MF_CHECKED) != 0;
}

static BOOL WaitForIntMessage(HWND window,UINT message,WPARAM wParam,
                              WPARAM lParam,int expected)
{
  DWORD waited = 0;

  for (;;) {
    if ((int)SendMessageW(window,message,wParam,lParam) == expected)
      return TRUE;
    if (waited >= IT_TIMEOUT_MS)
      return FALSE;
    Sleep(50);
    waited += 50;
  }
}

static BOOL WaitForMenuChecked(HWND main,UINT command,BOOL checked)
{
  DWORD waited = 0;

  for (;;) {
    if (MenuChecked(main,command) == checked)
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
  int lineMarginWidth;
  int selectionMarginWidth;
  BOOL ok = TRUE;

  if (!ItFindApplicationPath(application,_countof(application))) {
    wprintf(L"SKIP: application not built (set NP2_TEST_EXE to override)\n");
    return IT_EXIT_SKIP;
  }
  if (!ItCreateTestApplication(folder,_countof(folder),
        executable,_countof(executable),L"view-display-toggles",
        "[notepad2]\r\n[Settings]\r\nSaveSettings=0\r\n"
        "ShowLineNumbers=1\r\nShowSelectionMargin=1\r\n"
        "ShowIndentGuides=0\r\nViewWhiteSpace=0\r\nViewEOLs=0\r\n"
        "MatchBraces=1\r\nHighlightCurrentLine=0\r\n"
        "MarkOccurrences=0\r\nTabWidth=2\r\n")) {
    wprintf(L"FAIL: could not prepare the test application\n");
    return 1;
  }

  if (!ItStartTestApplication(folder,executable,L"-n",&process,&main,&editor)) {
    wprintf(L"FAIL: application did not start\n");
    ItRemoveTree(folder);
    return 1;
  }

  ItSetEditorText(editor,"alpha\tbeta\r\n{one (two)}\r\n");
  ok &= Expect(ItWaitForEditorTextEquals(editor,
                 "alpha\tbeta\r\n{one (two)}\r\n"),
               L"editor accepts sample text");

  lineMarginWidth = (int)SendMessageW(editor,SCI_GETMARGINWIDTHN,0,0);
  selectionMarginWidth = (int)SendMessageW(editor,SCI_GETMARGINWIDTHN,1,0);
  ok &= Expect(lineMarginWidth > 0,
               L"line numbers start visible");
  ok &= Expect(selectionMarginWidth > 0,
               L"selection margin starts visible");
  ok &= Expect((int)SendMessageW(editor,SCI_GETVIEWWS,0,0) == SCWS_INVISIBLE,
               L"whitespace display starts disabled");
  ok &= Expect((int)SendMessageW(editor,SCI_GETVIEWEOL,0,0) == 0,
               L"line ending display starts disabled");
  ok &= Expect((int)SendMessageW(editor,SCI_GETINDENTATIONGUIDES,0,0) ==
               SC_IV_NONE,
               L"indentation guides start disabled");
  ok &= Expect((int)SendMessageW(editor,SCI_GETCARETLINEVISIBLE,0,0) == 0,
               L"current line highlight starts disabled");
  ok &= Expect(MenuChecked(main,IDM_VIEW_SHOWWHITESPACE) == FALSE,
               L"whitespace menu item starts unchecked");
  ok &= Expect(MenuChecked(main,IDM_VIEW_MATCHBRACES) == TRUE,
               L"match braces menu item starts checked");

  ItSendCommand(main,IDM_VIEW_SHOWWHITESPACE);
  ok &= Expect(WaitForIntMessage(editor,SCI_GETVIEWWS,0,0,SCWS_VISIBLEALWAYS),
               L"Show Whitespace enables visible whitespace");
  ok &= Expect(WaitForMenuChecked(main,IDM_VIEW_SHOWWHITESPACE,TRUE),
               L"whitespace menu item becomes checked");
  ItSendCommand(main,IDM_VIEW_SHOWWHITESPACE);
  ok &= Expect(WaitForIntMessage(editor,SCI_GETVIEWWS,0,0,SCWS_INVISIBLE),
               L"Show Whitespace toggles off");
  ok &= Expect(WaitForMenuChecked(main,IDM_VIEW_SHOWWHITESPACE,FALSE),
               L"whitespace menu item becomes unchecked");

  ItSendCommand(main,IDM_VIEW_SHOWEOLS);
  ok &= Expect(WaitForIntMessage(editor,SCI_GETVIEWEOL,0,0,1),
               L"Show End of Line enables line ending markers");
  ok &= Expect(WaitForMenuChecked(main,IDM_VIEW_SHOWEOLS,TRUE),
               L"end of line menu item becomes checked");
  ItSendCommand(main,IDM_VIEW_SHOWEOLS);
  ok &= Expect(WaitForIntMessage(editor,SCI_GETVIEWEOL,0,0,0),
               L"Show End of Line toggles off");
  ok &= Expect(WaitForMenuChecked(main,IDM_VIEW_SHOWEOLS,FALSE),
               L"end of line menu item becomes unchecked");

  ItSendCommand(main,IDM_VIEW_SHOWINDENTGUIDES);
  ok &= Expect((int)SendMessageW(editor,SCI_GETINDENTATIONGUIDES,0,0) !=
               SC_IV_NONE,
               L"Show Indentation Guides enables guide drawing");
  ok &= Expect(WaitForMenuChecked(main,IDM_VIEW_SHOWINDENTGUIDES,TRUE),
               L"indentation guides menu item becomes checked");
  ItSendCommand(main,IDM_VIEW_SHOWINDENTGUIDES);
  ok &= Expect(WaitForIntMessage(editor,SCI_GETINDENTATIONGUIDES,0,0,SC_IV_NONE),
               L"Show Indentation Guides toggles off");
  ok &= Expect(WaitForMenuChecked(main,IDM_VIEW_SHOWINDENTGUIDES,FALSE),
               L"indentation guides menu item becomes unchecked");

  ItSendCommand(main,IDM_VIEW_HILITECURRENTLINE);
  ok &= Expect(WaitForIntMessage(editor,SCI_GETCARETLINEVISIBLE,0,0,1),
               L"Highlight Current Line enables the caret line");
  ok &= Expect(WaitForMenuChecked(main,IDM_VIEW_HILITECURRENTLINE,TRUE),
               L"current line menu item becomes checked");
  ItSendCommand(main,IDM_VIEW_HILITECURRENTLINE);
  ok &= Expect(WaitForIntMessage(editor,SCI_GETCARETLINEVISIBLE,0,0,0),
               L"Highlight Current Line toggles off");
  ok &= Expect(WaitForMenuChecked(main,IDM_VIEW_HILITECURRENTLINE,FALSE),
               L"current line menu item becomes unchecked");

  ItSendCommand(main,IDM_VIEW_LINENUMBERS);
  ok &= Expect(WaitForIntMessage(editor,SCI_GETMARGINWIDTHN,0,0,0),
               L"Line Numbers hides the line number margin");
  ok &= Expect(WaitForMenuChecked(main,IDM_VIEW_LINENUMBERS,FALSE),
               L"line numbers menu item becomes unchecked");
  ItSendCommand(main,IDM_VIEW_LINENUMBERS);
  ok &= Expect(WaitForIntMessage(editor,SCI_GETMARGINWIDTHN,0,0,lineMarginWidth),
               L"Line Numbers restores the line number margin");
  ok &= Expect(WaitForMenuChecked(main,IDM_VIEW_LINENUMBERS,TRUE),
               L"line numbers menu item becomes checked");

  ItSendCommand(main,IDM_VIEW_MARGIN);
  ok &= Expect(WaitForIntMessage(editor,SCI_GETMARGINWIDTHN,1,0,0),
               L"Selection Margin hides the selection margin");
  ok &= Expect(WaitForMenuChecked(main,IDM_VIEW_MARGIN,FALSE),
               L"selection margin menu item becomes unchecked");
  ItSendCommand(main,IDM_VIEW_MARGIN);
  ok &= Expect(WaitForIntMessage(editor,SCI_GETMARGINWIDTHN,1,0,
                                 selectionMarginWidth),
               L"Selection Margin restores the selection margin");
  ok &= Expect(WaitForMenuChecked(main,IDM_VIEW_MARGIN,TRUE),
               L"selection margin menu item becomes checked");

  ItSendCommand(main,IDM_VIEW_MATCHBRACES);
  ok &= Expect(WaitForMenuChecked(main,IDM_VIEW_MATCHBRACES,FALSE),
               L"Match Braces toggles off");
  ItSendCommand(main,IDM_VIEW_MATCHBRACES);
  ok &= Expect(WaitForMenuChecked(main,IDM_VIEW_MATCHBRACES,TRUE),
               L"Match Braces toggles back on");

  ok &= Expect(ItEditorTextEquals(editor,"alpha\tbeta\r\n{one (two)}\r\n"),
               L"document text is preserved across display toggles");

  ok &= Expect(ItCloseApplicationDiscard(&process,main),
               L"application closes cleanly");
  ItRemoveTree(folder);
  return ItFinish();
}
