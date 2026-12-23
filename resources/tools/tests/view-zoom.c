// Editor zoom integration test.
//
// Drives Zoom In, Zoom Out and Reset Zoom through the real application and
// checks that the Scintilla zoom level follows each command while the document
// stays intact.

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
  int i;
  BOOL ok = TRUE;

  if (!ItFindApplicationPath(application,_countof(application))) {
    wprintf(L"SKIP: application not built (set NP2_TEST_EXE to override)\n");
    return IT_EXIT_SKIP;
  }
  if (!ItCreateTestApplication(folder,_countof(folder),
        executable,_countof(executable),L"view-zoom",
        "[notepad2]\r\n[Settings]\r\nSaveSettings=0\r\nTabWidth=2\r\n")) {
    wprintf(L"FAIL: could not prepare the test application\n");
    return 1;
  }

  if (!ItStartTestApplication(folder,executable,L"-n",&process,&main,&editor)) {
    wprintf(L"FAIL: application did not start\n");
    ItRemoveTree(folder);
    return 1;
  }

  ItSetEditorText(editor,"zoom level test\r\nsecond line\r\n");
  ok &= Expect(ItWaitForEditorTextEquals(editor,
                 "zoom level test\r\nsecond line\r\n"),
               L"editor accepts sample text");
  ok &= Expect(ItEditorZoom(editor) == 0,
               L"editor starts at the default zoom level");

  ItSendCommand(main,IDM_VIEW_ZOOMIN);
  ok &= Expect(ItWaitForEditorZoom(editor,1),
               L"Zoom In increases the zoom level by one");

  ItSendCommand(main,IDM_VIEW_ZOOMIN);
  ok &= Expect(ItWaitForEditorZoom(editor,2),
               L"a second Zoom In reaches level two");

  ItSendCommand(main,IDM_VIEW_ZOOMOUT);
  ok &= Expect(ItWaitForEditorZoom(editor,1),
               L"Zoom Out decreases the zoom level by one");

  ItSendCommand(main,IDM_VIEW_ZOOMOUT);
  ok &= Expect(ItWaitForEditorZoom(editor,0),
               L"Zoom Out returns to the default level");

  for (i = 0; i < 5; i++)
    ItSendCommand(main,IDM_VIEW_ZOOMIN);
  ok &= Expect(ItWaitForEditorZoom(editor,5),
               L"repeated Zoom In commands accumulate");

  ItSendCommand(main,IDM_VIEW_RESETZOOM);
  ok &= Expect(ItWaitForEditorZoom(editor,0),
               L"Reset Zoom returns to level zero");

  ok &= Expect(ItEditorTextEquals(editor,
                 "zoom level test\r\nsecond line\r\n"),
               L"document text is preserved across zoom changes");

  ok &= Expect(ItCloseApplicationDiscard(&process,main),
               L"application closes cleanly");
  ItRemoveTree(folder);
  return ItFinish();
}
