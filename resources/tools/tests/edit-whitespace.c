// Whitespace cleanup integration test.
//
// Covers trimming trailing blanks, compressing spaces, merging or removing
// blank lines, stripping the first/last character of every line, and padding
// lines with spaces to a common width.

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
        executable,_countof(executable),L"edit-whitespace",
        "[notepad2]\r\n[Settings]\r\nSaveSettings=0\r\n")) {
    wprintf(L"FAIL: could not prepare the test application\n");
    return 1;
  }

  if (!ItStartTestApplication(folder,executable,L"-n",&process,&main,&editor)) {
    wprintf(L"FAIL: application did not start\n");
    ItRemoveTree(folder);
    return 1;
  }

  ItSetEditorText(editor,"a  \r\nb\t\r\nc   ");
  ok &= Expect(ItWaitForEditorTextEquals(editor,"a  \r\nb\t\r\nc   "),
               L"editor accepts trailing blanks");
  ItSendCommand(main,IDM_EDIT_TRIMLINES);
  ok &= Expect(ItWaitForEditorTextEquals(editor,"a\r\nb\r\nc"),
               L"trim lines removes trailing spaces and tabs");

  ItSetEditorText(editor,"  a   b\t\tc  \r\n  d  ");
  ok &= Expect(ItWaitForEditorTextEquals(editor,"  a   b\t\tc  \r\n  d  "),
               L"editor accepts loose spacing");
  ItSendCommand(main,IDM_EDIT_COMPRESSWS);
  ok &= Expect(ItWaitForEditorTextEquals(editor,"a b c\r\nd"),
               L"compress whitespace trims edges and collapses runs");

  ItSetEditorText(editor,"a\r\n\r\n\r\nb\r\n\r\nc");
  ok &= Expect(ItWaitForEditorTextEquals(editor,"a\r\n\r\n\r\nb\r\n\r\nc"),
               L"editor accepts repeated blank lines");
  ItSendCommand(main,IDM_EDIT_MERGEBLANKLINES);
  ok &= Expect(ItWaitForEditorTextEquals(editor,"a\r\n\r\nb\r\n\r\nc"),
               L"merge blank lines leaves one blank line per run");

  ItSetEditorText(editor,"a\r\n\r\n\r\nb\r\n\r\nc");
  ok &= Expect(ItWaitForEditorTextEquals(editor,"a\r\n\r\n\r\nb\r\n\r\nc"),
               L"editor resets for blank line removal");
  ItSendCommand(main,IDM_EDIT_REMOVEBLANKLINES);
  ok &= Expect(ItWaitForEditorTextEquals(editor,"a\r\nb\r\nc"),
               L"remove blank lines drops all empty lines");

  ItSetEditorText(editor,"abc\r\ndef\r\n");
  ok &= Expect(ItWaitForEditorTextEquals(editor,"abc\r\ndef\r\n"),
               L"editor accepts lines for character stripping");
  ItSendCommand(main,IDM_EDIT_STRIP1STCHAR);
  ok &= Expect(ItWaitForEditorTextEquals(editor,"bc\r\nef\r\n"),
               L"strip first character removes one character per line");
  ItSendCommand(main,IDM_EDIT_STRIPLASTCHAR);
  ok &= Expect(ItWaitForEditorTextEquals(editor,"b\r\ne\r\n"),
               L"strip last character removes the last character per line");
  ItSendCommand(main,IDM_EDIT_STRIPLASTCHAR);
  ok &= Expect(ItWaitForEditorTextEquals(editor,"\r\n\r\n"),
               L"strip last character leaves empty lines untouched");

  ItSetEditorText(editor,"a\r\nbb\r\nccc");
  ok &= Expect(ItWaitForEditorTextEquals(editor,"a\r\nbb\r\nccc"),
               L"editor accepts lines for padding");
  ItSendCommand(main,IDM_EDIT_PADWITHSPACES);
  ok &= Expect(ItWaitForEditorTextEquals(editor,"a  \r\nbb \r\nccc"),
               L"pad with spaces pads lines to the longest line");

  ok &= Expect(ItCloseApplicationDiscard(&process,main),
               L"application closes cleanly");
  ItRemoveTree(folder);
  return ItFinish();
}
