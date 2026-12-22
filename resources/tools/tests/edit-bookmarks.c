// Bookmark integration test.
//
// Toggles markers, walks through bookmarks with wrap-around in both
// directions, and clears all bookmarks.

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "integration_test.h"
#include "resource.h"

static int LineMarkerMask(HWND editor,int line)
{
  return (int)SendMessageW(editor,SCI_MARKERGET,(WPARAM)line,0);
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
        executable,_countof(executable),L"edit-bookmarks",
        "[notepad2]\r\n[Settings]\r\nSaveSettings=0\r\n"
        "ShowLineNumbers=1\r\n")) {
    wprintf(L"FAIL: could not prepare the test application\n");
    return 1;
  }

  if (!ItStartTestApplication(folder,executable,L"-n",&process,&main,&editor)) {
    wprintf(L"FAIL: application did not start\n");
    ItRemoveTree(folder);
    return 1;
  }

  ItSetEditorText(editor,"line0\r\nline1\r\nline2\r\nline3\r\nline4");
  ok &= Expect(ItWaitForEditorTextEquals(editor,
                 "line0\r\nline1\r\nline2\r\nline3\r\nline4"),
               L"editor accepts five lines");
  ok &= Expect(LineMarkerMask(editor,1) == 0,
               L"lines start without markers");

  ItEditorSetCaret(editor,7);
  ItSendCommand(main,BME_EDIT_BOOKMARKTOGGLE);
  ok &= Expect((LineMarkerMask(editor,1) & 1) != 0,
               L"toggle adds a bookmark marker to the current line");
  ok &= Expect((LineMarkerMask(editor,0) & 1) == 0,
               L"neighboring lines remain unmarked");

  ItSendCommand(main,BME_EDIT_BOOKMARKTOGGLE);
  ok &= Expect((LineMarkerMask(editor,1) & 1) == 0,
               L"toggle again removes the bookmark marker");

  ItSendCommand(main,BME_EDIT_BOOKMARKTOGGLE);
  ok &= Expect((LineMarkerMask(editor,1) & 1) != 0,
               L"bookmark is restored on line one");
  ItEditorSetCaret(editor,21);
  ItSendCommand(main,BME_EDIT_BOOKMARKTOGGLE);
  ok &= Expect((LineMarkerMask(editor,3) & 1) != 0,
               L"second bookmark is added on line three");

  ItEditorSetCaret(editor,0);
  ItSendCommand(main,BME_EDIT_BOOKMARKNEXT);
  ok &= Expect(ItEditorLine(editor) == 1,
               L"next bookmark jumps to the first marked line");
  ItSendCommand(main,BME_EDIT_BOOKMARKNEXT);
  ok &= Expect(ItEditorLine(editor) == 3,
               L"next bookmark jumps to the second marked line");
  ItSendCommand(main,BME_EDIT_BOOKMARKNEXT);
  ok &= Expect(ItEditorLine(editor) == 1,
               L"next bookmark wraps to the first marked line");

  ItEditorSetCaret(editor,28);
  ItSendCommand(main,BME_EDIT_BOOKMARKPREV);
  ok &= Expect(ItEditorLine(editor) == 3,
               L"previous bookmark jumps to the previous marked line");
  ItSendCommand(main,BME_EDIT_BOOKMARKPREV);
  ok &= Expect(ItEditorLine(editor) == 1,
               L"previous bookmark jumps to the first marked line");
  ItSendCommand(main,BME_EDIT_BOOKMARKPREV);
  ok &= Expect(ItEditorLine(editor) == 3,
               L"previous bookmark wraps to the last marked line");

  ItSendCommand(main,BME_EDIT_BOOKMARKCLEAR);
  ok &= Expect(LineMarkerMask(editor,1) == 0 &&
               LineMarkerMask(editor,3) == 0,
               L"clear removes all bookmark markers");

  ItEditorSetCaret(editor,0);
  ItSendCommand(main,BME_EDIT_BOOKMARKNEXT);
  ok &= Expect(ItEditorLine(editor) == 0,
               L"next bookmark does nothing when no bookmarks remain");

  ok &= Expect(ItCloseApplicationDiscard(&process,main),
               L"application closes cleanly");
  ItRemoveTree(folder);
  return ItFinish();
}
