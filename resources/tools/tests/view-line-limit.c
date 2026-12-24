// Long line limit integration test.
//
// Starts with the long line marker disabled and checks that increasing the
// limit first enables the marker and then adjusts the Scintilla edge column,
// with decreasing restoring the previous column.

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "integration_test.h"
#include "resource.h"

static int EdgeMode(HWND editor)
{
  return (int)SendMessageW(editor,SCI_GETEDGEMODE,0,0);
}

static int EdgeColumn(HWND editor)
{
  return (int)SendMessageW(editor,SCI_GETEDGECOLUMN,0,0);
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
        executable,_countof(executable),L"view-line-limit",
        "[notepad2]\r\n[Settings]\r\nSaveSettings=0\r\n"
        "MarkLongLines=0\r\nLongLinesLimit=80\r\nLongLineMode=1\r\n")) {
    wprintf(L"FAIL: could not prepare the test application\n");
    return 1;
  }

  if (!ItStartTestApplication(folder,executable,L"-n",&process,&main,&editor)) {
    wprintf(L"FAIL: application did not start\n");
    ItRemoveTree(folder);
    return 1;
  }

  ItSetEditorText(editor,"long line marker sample\r\n");
  ok &= Expect(ItWaitForEditorTextEquals(editor,"long line marker sample\r\n"),
               L"editor accepts sample text");
  ok &= Expect(EdgeMode(editor) == EDGE_NONE,
               L"long line marker starts disabled from settings");
  ok &= Expect(EdgeColumn(editor) == 80,
               L"long line column starts at the configured limit");

  ItSendCommand(main,CMD_INCLINELIMIT);
  ok &= Expect(EdgeMode(editor) == EDGE_LINE,
               L"increase limit enables the long line marker when off");
  ok &= Expect(EdgeColumn(editor) == 80,
               L"enabling the marker keeps the configured limit");

  ItSendCommand(main,CMD_INCLINELIMIT);
  ok &= Expect(EdgeColumn(editor) == 81,
               L"increase long line limit advances the edge column");
  ok &= Expect(EdgeMode(editor) == EDGE_LINE,
               L"long line marker stays enabled after increasing");

  ItSendCommand(main,CMD_DECLINELIMIT);
  ok &= Expect(EdgeColumn(editor) == 80,
               L"decrease long line limit moves the edge column back");

  ok &= Expect(ItCloseApplicationDiscard(&process,main),
               L"application closes cleanly");
  ItRemoveTree(folder);
  return ItFinish();
}
