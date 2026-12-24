// Main menu command integration test.
//
// Checks that the commands previously reachable only through accelerators are
// present in the main menu and that selection-dependent entries follow the
// same enabled states as the editor state.

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "integration_test.h"
#include "resource.h"

static void InitMenu(HWND main)
{
  SendMessageTimeoutW(main,WM_INITMENU,(WPARAM)GetMenu(main),0,
                      SMTO_ABORTIFHUNG,IT_TIMEOUT_MS,NULL);
}

static BOOL MenuChecked(HWND main,UINT command)
{
  UINT state;

  InitMenu(main);
  state = ItMenuCommandState(main,command);
  return state != 0xFFFFFFFF && (state & MF_CHECKED) != 0;
}

static BOOL MenuEnabled(HWND main,UINT command)
{
  UINT state;

  InitMenu(main);
  state = ItMenuCommandState(main,command);
  return state != 0xFFFFFFFF &&
         (state & (MF_GRAYED | MF_DISABLED)) == 0;
}

int wmain(void)
{
  static const UINT commands[] = {
    IDM_EDIT_SELECTWORD,
    IDM_EDIT_SELECTLINE,
    CMD_FINDNEXTSEL,
    CMD_FINDPREVSEL,
    CMD_INCREASENUM,
    CMD_DECREASENUM,
    CMD_INCLINELIMIT,
    CMD_DECLINELIMIT,
    CMD_LEXDEFAULT,
    CMD_LEXHTML,
    CMD_LEXXML,
    CMD_TOGGLETITLE,
    CMD_JUMP2SELSTART,
    CMD_JUMP2SELEND,
    CMD_COPYPATHNAME,
    CMD_COPYWINPOS,
    CMD_DEFAULTWINPOS
  };
  WCHAR application[MAX_PATH];
  WCHAR folder[MAX_PATH];
  WCHAR executable[MAX_PATH_LONG];
  PROCESS_INFORMATION process;
  HWND main = NULL;
  HWND editor = NULL;
  size_t i;
  BOOL ok = TRUE;

  if (!ItFindApplicationPath(application,_countof(application))) {
    wprintf(L"SKIP: application not built (set NP2_TEST_EXE to override)\n");
    return IT_EXIT_SKIP;
  }
  if (!ItCreateTestApplication(folder,_countof(folder),
        executable,_countof(executable),L"menu-main-commands",
        "[notepad2]\r\n[Settings]\r\nSaveSettings=0\r\nTabWidth=2\r\n")) {
    wprintf(L"FAIL: could not prepare the test application\n");
    return 1;
  }

  if (!ItStartTestApplication(folder,executable,L"-n",&process,&main,&editor)) {
    wprintf(L"FAIL: application did not start\n");
    ItRemoveTree(folder);
    return 1;
  }

  InitMenu(main);
  for (i = 0; i < _countof(commands); i++) {
    ok &= Expect(ItMenuCommandState(main,commands[i]) != 0xFFFFFFFF,
                 L"previously hidden command is present in the main menu");
  }

  ItSetEditorText(editor,"one 42 two");
  ok &= Expect(ItWaitForEditorTextEquals(editor,"one 42 two"),
               L"editor accepts text for menu state checks");
  ItEditorSetCaret(editor,0);

  ok &= Expect(!MenuEnabled(main,CMD_JUMP2SELSTART) &&
               !MenuEnabled(main,CMD_JUMP2SELEND),
               L"goto selection commands are disabled without a selection");
  ok &= Expect(!MenuEnabled(main,CMD_INCREASENUM) &&
               !MenuEnabled(main,CMD_DECREASENUM),
               L"number commands are disabled without a selection");
  ok &= Expect(!MenuEnabled(main,IDM_VIEW_SHOWEXCERPT) &&
               !MenuEnabled(main,CMD_TOGGLETITLE),
               L"excerpt commands are disabled without a selection or excerpt");
  ok &= Expect(MenuEnabled(main,CMD_FINDNEXTSEL) &&
               MenuEnabled(main,CMD_FINDPREVSEL),
               L"find selection commands are enabled without a selection");
  ok &= Expect(MenuEnabled(main,CMD_INCLINELIMIT) &&
               MenuEnabled(main,CMD_DECLINELIMIT),
               L"long line limit commands are always enabled");
  ok &= Expect(MenuEnabled(main,CMD_LEXDEFAULT) &&
               MenuEnabled(main,CMD_LEXHTML) &&
               MenuEnabled(main,CMD_LEXXML),
               L"lexer scheme commands are always enabled");
  ok &= Expect(MenuEnabled(main,CMD_COPYPATHNAME) &&
               MenuEnabled(main,CMD_COPYWINPOS) &&
               MenuEnabled(main,CMD_DEFAULTWINPOS),
               L"path and window commands are always enabled");

  ItEditorSetSelection(editor,4,6);
  ok &= Expect(MenuEnabled(main,CMD_JUMP2SELSTART) &&
               MenuEnabled(main,CMD_JUMP2SELEND),
               L"goto selection commands are enabled with a selection");
  ok &= Expect(MenuEnabled(main,CMD_INCREASENUM) &&
               MenuEnabled(main,CMD_DECREASENUM),
               L"number commands are enabled with a selection");
  ok &= Expect(MenuEnabled(main,IDM_VIEW_SHOWEXCERPT) &&
               MenuEnabled(main,CMD_TOGGLETITLE),
               L"excerpt commands are enabled with a selection");

  ItSendCommand(main,CMD_TOGGLETITLE);
  ItEditorSetCaret(editor,0);
  ok &= Expect(MenuEnabled(main,IDM_VIEW_SHOWEXCERPT) &&
               MenuEnabled(main,CMD_TOGGLETITLE),
               L"excerpt commands stay enabled while an excerpt is shown");
  ok &= Expect(MenuChecked(main,IDM_VIEW_SHOWEXCERPT),
               L"text excerpt radio item is checked while an excerpt is shown");

  ok &= Expect(ItCloseApplicationDiscard(&process,main),
               L"application closes cleanly");
  ItRemoveTree(folder);
  return ItFinish();
}
