// Mark occurrences integration test.
//
// Selects a word and checks the indicator ranges produced by the three
// occurrence colours, whole-word matching and case matching, then turns the
// feature off and confirms the marks are cleared.

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "integration_test.h"
#include "resource.h"

static int IndicatorAt(HWND editor,int position)
{
  return (int)SendMessageW(editor,SCI_INDICATORVALUEAT,
                           1,(LPARAM)position);
}

static BOOL WaitForIndicator(HWND editor,int position,int expected)
{
  DWORD waited = 0;

  for (;;) {
    if (IndicatorAt(editor,position) == expected)
      return TRUE;
    if (waited >= IT_TIMEOUT_MS)
      return FALSE;
    Sleep(50);
    waited += 50;
  }
}

static BOOL MenuChecked(HWND main,UINT command)
{
  UINT state;

  SendMessageTimeoutW(main,WM_INITMENU,(WPARAM)GetMenu(main),0,
                      SMTO_ABORTIFHUNG,IT_TIMEOUT_MS,NULL);
  state = ItMenuCommandState(main,command);
  return state != 0xFFFFFFFF && (state & MF_CHECKED) != 0;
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
  BOOL ok = TRUE;

  if (!ItFindApplicationPath(application,_countof(application))) {
    wprintf(L"SKIP: application not built (set NP2_TEST_EXE to override)\n");
    return IT_EXIT_SKIP;
  }
  if (!ItCreateTestApplication(folder,_countof(folder),
        executable,_countof(executable),L"view-mark-occurrences",
        "[notepad2]\r\n[Settings]\r\nSaveSettings=0\r\n"
        "MarkOccurrences=1\r\nMarkOccurrencesMatchCase=0\r\n"
        "MarkOccurrencesMatchWholeWords=1\r\nTabWidth=2\r\n")) {
    wprintf(L"FAIL: could not prepare the test application\n");
    return 1;
  }

  if (!ItStartTestApplication(folder,executable,L"-n",&process,&main,&editor)) {
    wprintf(L"FAIL: application did not start\n");
    ItRemoveTree(folder);
    return 1;
  }

  ItSetEditorText(editor,"apple apple pie\r\npineapple\r\nAPPLE\r\n");
  ok &= Expect(ItWaitForEditorTextEquals(editor,
                 "apple apple pie\r\npineapple\r\nAPPLE\r\n"),
               L"editor accepts the sample words");
  ok &= Expect(IndicatorAt(editor,0) == 0,
               L"no occurrences are marked before selecting text");

  ItEditorSetSelection(editor,0,5);
  ok &= Expect(WaitForIndicator(editor,0,1) &&
               IndicatorAt(editor,1) == 1 &&
               IndicatorAt(editor,5) == 0,
               L"the selected word is marked as an occurrence");
  ok &= Expect(IndicatorAt(editor,6) == 1 &&
               IndicatorAt(editor,10) == 1 &&
               IndicatorAt(editor,11) == 0,
               L"a second whole-word occurrence is marked");
  ok &= Expect(IndicatorAt(editor,21) == 0 &&
               IndicatorAt(editor,25) == 0,
               L"an embedded substring is not marked with whole words on");
  ok &= Expect(IndicatorAt(editor,28) == 1 &&
               IndicatorAt(editor,32) == 1 &&
               IndicatorAt(editor,33) == 0,
               L"case-insensitive matching marks the uppercase occurrence");
  ok &= Expect(MenuChecked(main,IDM_VIEW_MARKOCCURRENCES_RED) == TRUE,
               L"the red occurrence option starts checked");
  ok &= Expect(MenuChecked(main,IDM_VIEW_MARKOCCURRENCES_WORD) == TRUE,
               L"the whole-word option starts checked");
  ok &= Expect(MenuChecked(main,IDM_VIEW_MARKOCCURRENCES_CASE) == FALSE,
               L"the match-case option starts unchecked");

  ItSendCommand(main,IDM_VIEW_MARKOCCURRENCES_CASE);
  ok &= Expect(WaitForIndicator(editor,28,0) &&
               IndicatorAt(editor,0) == 1 &&
               IndicatorAt(editor,6) == 1,
               L"enabling match case removes the uppercase occurrence");
  ok &= Expect(WaitForMenuChecked(main,IDM_VIEW_MARKOCCURRENCES_CASE,TRUE),
               L"the match-case option becomes checked");

  ItSendCommand(main,IDM_VIEW_MARKOCCURRENCES_WORD);
  ok &= Expect(WaitForIndicator(editor,21,1) &&
               IndicatorAt(editor,0) == 1 &&
               IndicatorAt(editor,6) == 1,
               L"disabling whole words marks the embedded substring");
  ok &= Expect(IndicatorAt(editor,28) == 0,
               L"case matching still excludes the uppercase occurrence");
  ok &= Expect(WaitForMenuChecked(main,IDM_VIEW_MARKOCCURRENCES_WORD,FALSE),
               L"the whole-word option becomes unchecked");

  ItSendCommand(main,IDM_VIEW_MARKOCCURRENCES_GREEN);
  ok &= Expect(WaitForMenuChecked(main,IDM_VIEW_MARKOCCURRENCES_GREEN,TRUE) &&
               MenuChecked(main,IDM_VIEW_MARKOCCURRENCES_RED) == FALSE,
               L"choosing green updates the radio selection");
  ItSendCommand(main,IDM_VIEW_MARKOCCURRENCES_BLUE);
  ok &= Expect(WaitForMenuChecked(main,IDM_VIEW_MARKOCCURRENCES_BLUE,TRUE) &&
               MenuChecked(main,IDM_VIEW_MARKOCCURRENCES_GREEN) == FALSE,
               L"choosing blue updates the radio selection");
  ok &= Expect(IndicatorAt(editor,0) == 1 && IndicatorAt(editor,21) == 1,
               L"occurrence ranges remain marked after changing the colour");

  ItSendCommand(main,IDM_VIEW_MARKOCCURRENCES_OFF);
  ok &= Expect(WaitForIndicator(editor,0,0) &&
               IndicatorAt(editor,6) == 0 &&
               IndicatorAt(editor,21) == 0,
               L"turning occurrences off clears all marks");
  ok &= Expect(WaitForMenuChecked(main,IDM_VIEW_MARKOCCURRENCES_OFF,TRUE),
               L"the off option becomes checked");
  ok &= Expect((ItMenuCommandState(main,IDM_VIEW_MARKOCCURRENCES_CASE) &
                (MF_GRAYED | MF_DISABLED)) != 0 &&
               (ItMenuCommandState(main,IDM_VIEW_MARKOCCURRENCES_WORD) &
                (MF_GRAYED | MF_DISABLED)) != 0,
               L"case and word options are disabled while occurrences are off");

  ok &= Expect(ItCloseApplicationDiscard(&process,main),
               L"application closes cleanly");
  ItRemoveTree(folder);
  return ItFinish();
}
