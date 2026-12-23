// Tabs-as-spaces and tab settings integration test.
//
// Toggles the Tabs as Spaces option and drives the Tab Settings dialog:
// initial values, cancel, invalid input, apply and reopen.

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "integration_test.h"
#include "resource.h"

static BOOL WaitForEditorInt(HWND editor,UINT message,int expected)
{
  DWORD waited = 0;

  for (;;) {
    if ((int)SendMessageW(editor,message,0,0) == expected)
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

static BOOL OpenTabSettings(HWND main,DWORD pid,HWND *dialog)
{
  if (!ItPostCommand(main,IDM_VIEW_TABSETTINGS))
    return FALSE;
  return ItWaitForDialog(pid,dialog);
}

int wmain(void)
{
  WCHAR application[MAX_PATH];
  WCHAR folder[MAX_PATH];
  WCHAR executable[MAX_PATH_LONG];
  PROCESS_INFORMATION process;
  HWND main = NULL;
  HWND editor = NULL;
  HWND dialog = NULL;
  WCHAR value[32];
  BOOL ok = TRUE;

  if (!ItFindApplicationPath(application,_countof(application))) {
    wprintf(L"SKIP: application not built (set NP2_TEST_EXE to override)\n");
    return IT_EXIT_SKIP;
  }
  if (!ItCreateTestApplication(folder,_countof(folder),
        executable,_countof(executable),L"view-tabsasspaces",
        "[notepad2]\r\n[Settings]\r\nSaveSettings=0\r\n"
        "TabsAsSpaces=1\r\nTabIndents=1\r\nBackspaceUnindents=0\r\n"
        "TabWidth=4\r\nIndentWidth=4\r\n")) {
    wprintf(L"FAIL: could not prepare the test application\n");
    return 1;
  }

  if (!ItStartTestApplication(folder,executable,L"-n",&process,&main,&editor)) {
    wprintf(L"FAIL: application did not start\n");
    ItRemoveTree(folder);
    return 1;
  }

  ok &= Expect(ItEditorUseTabs(editor) == 0,
               L"tabs as spaces starts enabled in the editor");
  ok &= Expect((int)SendMessageW(editor,SCI_GETTABWIDTH,0,0) == 4,
               L"initial tab width is applied to the editor");
  ok &= Expect((int)SendMessageW(editor,SCI_GETINDENT,0,0) == 4,
               L"initial indent width is applied to the editor");
  ok &= Expect((int)SendMessageW(editor,SCI_GETTABINDENTS,0,0) != 0,
               L"initial tab indents setting is applied to the editor");
  ok &= Expect((int)SendMessageW(editor,SCI_GETBACKSPACEUNINDENTS,0,0) == 0,
               L"initial backspace unindents setting is applied to the editor");
  ok &= Expect(WaitForMenuChecked(main,IDM_VIEW_TABSASSPACES,TRUE),
               L"the tabs as spaces menu item starts checked");

  ItSendCommand(main,IDM_VIEW_TABSASSPACES);
  ok &= Expect(WaitForEditorInt(editor,SCI_GETUSETABS,1),
               L"toggling tabs as spaces off makes the editor insert tabs");
  ok &= Expect(WaitForMenuChecked(main,IDM_VIEW_TABSASSPACES,FALSE),
               L"the tabs as spaces menu item becomes unchecked");
  ItSendCommand(main,IDM_VIEW_TABSASSPACES);
  ok &= Expect(WaitForEditorInt(editor,SCI_GETUSETABS,0),
               L"toggling tabs as spaces back on inserts spaces again");
  ok &= Expect(WaitForMenuChecked(main,IDM_VIEW_TABSASSPACES,TRUE),
               L"the tabs as spaces menu item becomes checked again");

  ok &= Expect(OpenTabSettings(main,process.dwProcessId,&dialog),
               L"Tab Settings dialog opens");
  ItGetDialogItemText(dialog,100,value,_countof(value));
  ok &= Expect(wcscmp(value,L"4") == 0,
               L"Tab Settings shows the current tab width");
  ItGetDialogItemText(dialog,101,value,_countof(value));
  ok &= Expect(wcscmp(value,L"4") == 0,
               L"Tab Settings shows the current indent width");
  ok &= Expect(ItIsDialogChecked(dialog,102) == TRUE,
               L"Tab Settings shows tabs as spaces checked");
  ok &= Expect(ItIsDialogChecked(dialog,103) == TRUE,
               L"Tab Settings shows tab indents checked");
  ok &= Expect(ItIsDialogChecked(dialog,104) == FALSE,
               L"Tab Settings shows backspace unindents unchecked");

  ItSetDialogItemText(dialog,100,L"8");
  ok &= Expect(ItCloseDialog(dialog,IDCANCEL),
               L"Tab Settings cancels cleanly");
  ok &= Expect(WaitForEditorInt(editor,SCI_GETTABWIDTH,4),
               L"cancelling Tab Settings leaves the tab width unchanged");
  ok &= Expect(ItEditorUseTabs(editor) == 0,
               L"cancelling Tab Settings leaves tabs as spaces enabled");

  ok &= Expect(OpenTabSettings(main,process.dwProcessId,&dialog),
               L"Tab Settings dialog reopens");
  ok &= Expect(ItSetDialogItemText(dialog,100,L"abc"),
               L"Tab Settings accepts invalid text for validation");
  ItClickDialogControl(dialog,IDOK);
  Sleep(200);
  ok &= Expect(IsWindow(dialog) != FALSE,
               L"invalid tab width keeps the dialog open");
  ok &= Expect(ItSetDialogItemText(dialog,100,L"8") &&
               ItSetDialogItemText(dialog,101,L"6"),
               L"Tab Settings accepts valid widths");
  ItSetDialogCheck(dialog,102,FALSE);
  ItSetDialogCheck(dialog,103,FALSE);
  ItSetDialogCheck(dialog,104,TRUE);
  ok &= Expect(ItCloseDialog(dialog,IDOK),
               L"Tab Settings accepts the new values");

  ok &= Expect(WaitForEditorInt(editor,SCI_GETTABWIDTH,8),
               L"the new tab width is applied to the editor");
  ok &= Expect(WaitForEditorInt(editor,SCI_GETINDENT,6),
               L"the new indent width is applied to the editor");
  ok &= Expect(WaitForEditorInt(editor,SCI_GETUSETABS,1),
               L"unchecking tabs as spaces makes the editor insert tabs");
  ok &= Expect(WaitForEditorInt(editor,SCI_GETTABINDENTS,0),
               L"unchecking tab indents is applied to the editor");
  ok &= Expect(WaitForEditorInt(editor,SCI_GETBACKSPACEUNINDENTS,1),
               L"checking backspace unindents is applied to the editor");
  ok &= Expect(WaitForMenuChecked(main,IDM_VIEW_TABSASSPACES,FALSE),
               L"the tabs as spaces menu item follows the dialog");

  ok &= Expect(OpenTabSettings(main,process.dwProcessId,&dialog),
               L"Tab Settings reopens with the saved values");
  ItGetDialogItemText(dialog,100,value,_countof(value));
  ok &= Expect(wcscmp(value,L"8") == 0,
               L"reopened dialog shows the updated tab width");
  ItGetDialogItemText(dialog,101,value,_countof(value));
  ok &= Expect(wcscmp(value,L"6") == 0,
               L"reopened dialog shows the updated indent width");
  ok &= Expect(ItIsDialogChecked(dialog,102) == FALSE &&
               ItIsDialogChecked(dialog,103) == FALSE &&
               ItIsDialogChecked(dialog,104) == TRUE,
               L"reopened dialog shows the updated checkboxes");
  ok &= Expect(ItCloseDialog(dialog,IDCANCEL),
               L"reopened dialog cancels cleanly");

  ok &= Expect(ItCloseApplicationDiscard(&process,main),
               L"application closes cleanly");
  ItRemoveTree(folder);
  return ItFinish();
}
