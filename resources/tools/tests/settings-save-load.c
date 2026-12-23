// Settings save and load integration test.
//
// Changes several view and editor settings, saves them with Save Settings Now,
// checks the written settings file, restarts the application and verifies that
// the saved state is restored. Also checks that SaveSettings=0 does not write
// unrelated setting changes on exit.

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "integration_test.h"
#include "resource.h"

#define TEST_IDC_STATUSBAR 0xFB00
#define TEST_IDC_REBAR     0xFB02

static BOOL MenuChecked(HWND main,UINT command)
{
  UINT state;

  SendMessageTimeoutW(main,WM_INITMENU,(WPARAM)GetMenu(main),0,
                      SMTO_ABORTIFHUNG,IT_TIMEOUT_MS,NULL);
  state = ItMenuCommandState(main,command);
  return state != 0xFFFFFFFF && (state & MF_CHECKED) != 0;
}

static BOOL WaitForWindowVisible(HWND window,BOOL visible)
{
  DWORD waited = 0;

  for (;;) {
    if ((IsWindowVisible(window) != FALSE) == visible)
      return TRUE;
    if (waited >= IT_TIMEOUT_MS)
      return FALSE;
    Sleep(50);
    waited += 50;
  }
}

static BOOL IsTopmost(HWND window)
{
  return (GetWindowLongPtrW(window,GWL_EXSTYLE) & WS_EX_TOPMOST) != 0;
}

static BOOL WaitForTopmost(HWND window,BOOL topmost)
{
  DWORD waited = 0;

  for (;;) {
    if (IsTopmost(window) == topmost)
      return TRUE;
    if (waited >= IT_TIMEOUT_MS)
      return FALSE;
    Sleep(50);
    waited += 50;
  }
}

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

int wmain(void)
{
  WCHAR application[MAX_PATH];
  WCHAR folder[MAX_PATH];
  WCHAR executable[MAX_PATH_LONG];
  WCHAR iniFile[MAX_PATH_LONG];
  PROCESS_INFORMATION process;
  HWND main = NULL;
  HWND editor = NULL;
  HWND dialog = NULL;
  HWND rebar = NULL;
  HWND status = NULL;
  BOOL ok = TRUE;

  if (!ItFindApplicationPath(application,_countof(application))) {
    wprintf(L"SKIP: application not built (set NP2_TEST_EXE to override)\n");
    return IT_EXIT_SKIP;
  }

  // First session: change settings, save them and verify the file.
  if (!ItCreateTestApplication(folder,_countof(folder),
        executable,_countof(executable),L"settings-save-load",
        "[notepad2]\r\n[Settings]\r\nSaveSettings=1\r\n"
        "WordWrap=0\r\nWordWrapMode=0\r\nWordWrapIndent=0\r\n"
        "TabWidth=2\r\nIndentWidth=2\r\nTabsAsSpaces=0\r\n"
        "ShowLineNumbers=1\r\nAlwaysOnTop=0\r\n"
        "ShowToolbar=1\r\nShowStatusbar=1\r\nRTL=0\r\n"
        "[Settings2]\r\nStickyWindowPosition=1\r\nDpiScale=100\r\n")) {
    wprintf(L"FAIL: could not prepare the test application\n");
    return 1;
  }
  swprintf_s(iniFile,_countof(iniFile),L"%ls\\notepad2.ini",folder);

  if (!ItStartTestApplication(folder,executable,L"-n",&process,&main,&editor)) {
    wprintf(L"FAIL: application did not start\n");
    ItRemoveTree(folder);
    return 1;
  }

  ok &= Expect(ItEditorWrapMode(editor) == SC_WRAP_NONE,
               L"word wrap starts disabled");
  ok &= Expect((int)SendMessageW(editor,SCI_GETTABWIDTH,0,0) == 2,
               L"the initial tab width is applied");
  ok &= Expect((int)SendMessageW(editor,SCI_GETINDENT,0,0) == 2,
               L"the initial indent width is applied");
  ok &= Expect(ItEditorUseTabs(editor) == 1,
               L"tabs start as tab characters");
  ok &= Expect((int)SendMessageW(editor,SCI_GETMARGINWIDTHN,0,0) > 0,
               L"line numbers start visible");
  ok &= Expect(!IsTopmost(main),
               L"the window does not start always on top");
  rebar = GetDlgItem(main,TEST_IDC_REBAR);
  status = GetDlgItem(main,TEST_IDC_STATUSBAR);
  ok &= Expect(rebar != NULL && status != NULL &&
               IsWindowVisible(rebar) && IsWindowVisible(status),
               L"the toolbar and status bar start visible");

  ItSendCommand(main,IDM_VIEW_WORDWRAP);
  ok &= Expect(ItEditorWrapMode(editor) == SC_WRAP_WORD,
               L"Word Wrap enables wrapping before saving");
  ItSendCommand(main,IDM_VIEW_LINENUMBERS);
  ok &= Expect(WaitForEditorInt(editor,SCI_GETMARGINWIDTHN,0),
               L"Line Numbers hides the line number margin before saving");
  ItSendCommand(main,IDM_VIEW_ALWAYSONTOP);
  ok &= Expect(WaitForTopmost(main,TRUE),
               L"Always On Top makes the window topmost before saving");
  ItSendCommand(main,IDM_VIEW_TOOLBAR);
  ok &= Expect(WaitForWindowVisible(rebar,FALSE),
               L"View Toolbar hides the toolbar before saving");
  ItSendCommand(main,IDM_VIEW_STATUSBAR);
  ok &= Expect(WaitForWindowVisible(status,FALSE),
               L"View Status Bar hides the status bar before saving");

  ok &= Expect(ItPostCommand(main,IDM_VIEW_TABSETTINGS),
               L"Tab Settings command is posted");
  ok &= Expect(ItWaitForDialog(process.dwProcessId,&dialog),
               L"Tab Settings dialog opens");
  ok &= Expect(ItSetDialogItemText(dialog,100,L"8") &&
               ItSetDialogItemText(dialog,101,L"4"),
               L"Tab Settings accepts the new widths");
  ItSetDialogCheck(dialog,102,TRUE);
  ItSetDialogCheck(dialog,103,TRUE);
  ItSetDialogCheck(dialog,104,FALSE);
  ok &= Expect(ItCloseDialog(dialog,IDOK),
               L"Tab Settings accepts the changes");
  ok &= Expect(WaitForEditorInt(editor,SCI_GETTABWIDTH,8),
               L"the new tab width is applied before saving");
  ok &= Expect(WaitForEditorInt(editor,SCI_GETINDENT,4),
               L"the new indent width is applied before saving");
  ok &= Expect(WaitForEditorInt(editor,SCI_GETUSETABS,0),
               L"tabs as spaces is applied before saving");

  ok &= Expect(ItPostCommand(main,IDM_VIEW_SAVESETTINGSNOW),
               L"Save Settings Now command is posted");
  ok &= Expect(ItWaitForDialog(process.dwProcessId,&dialog),
               L"Save Settings Now reports success");
  ok &= Expect(ItWaitForDialogText(dialog,
                 L"The current program settings have been saved."),
               L"the save confirmation describes the result");
  ok &= Expect(ItCloseDialog(dialog,IDOK),
               L"the save confirmation closes");

  ok &= Expect(ItWaitForFileContains(iniFile,"SaveSettings=1"),
               L"the settings file keeps SaveSettings=1");
  ok &= Expect(ItFileContains(iniFile,"WordWrap=1"),
               L"Save Settings Now writes WordWrap=1");
  ok &= Expect(ItFileContains(iniFile,"TabWidth=8"),
               L"Save Settings Now writes TabWidth=8");
  ok &= Expect(ItFileContains(iniFile,"IndentWidth=4"),
               L"Save Settings Now writes IndentWidth=4");
  ok &= Expect(ItFileContains(iniFile,"TabsAsSpaces=1"),
               L"Save Settings Now writes TabsAsSpaces=1");
  ok &= Expect(ItFileContains(iniFile,"ShowLineNumbers=0"),
               L"Save Settings Now writes ShowLineNumbers=0");
  ok &= Expect(ItFileContains(iniFile,"AlwaysOnTop=1"),
               L"Save Settings Now writes AlwaysOnTop=1");
  ok &= Expect(ItFileContains(iniFile,"ShowToolbar=0"),
               L"Save Settings Now writes ShowToolbar=0");
  ok &= Expect(ItFileContains(iniFile,"ShowStatusbar=0"),
               L"Save Settings Now writes ShowStatusbar=0");
  ok &= Expect(ItFileContains(iniFile,"DpiScale=100"),
               L"Save Settings Now writes the DPI scale");
  ok &= Expect(ItFileContains(iniFile,"DateTimeShort="),
               L"Save Settings Now writes the date-time short format key");
  ok &= Expect(ItFileContains(iniFile,"DateTimeLong="),
               L"Save Settings Now writes the date-time long format key");
  ok &= Expect(ItCloseApplication(&process,main),
               L"first application closes cleanly");

  // Second session: verify the saved state is restored on startup.
  if (!ItStartTestApplication(folder,executable,L"-n",&process,&main,&editor)) {
    wprintf(L"FAIL: application did not restart\n");
    ItRemoveTree(folder);
    return 1;
  }

  ok &= Expect(ItEditorWrapMode(editor) == SC_WRAP_WORD,
               L"the saved word wrap setting is restored");
  ok &= Expect((int)SendMessageW(editor,SCI_GETTABWIDTH,0,0) == 8,
               L"the saved tab width is restored");
  ok &= Expect((int)SendMessageW(editor,SCI_GETINDENT,0,0) == 4,
               L"the saved indent width is restored");
  ok &= Expect(ItEditorUseTabs(editor) == 0,
               L"the saved tabs as spaces setting is restored");
  ok &= Expect((int)SendMessageW(editor,SCI_GETMARGINWIDTHN,0,0) == 0,
               L"the hidden line number margin is restored");
  ok &= Expect(WaitForTopmost(main,TRUE),
               L"the saved always on top setting is restored");
  rebar = GetDlgItem(main,TEST_IDC_REBAR);
  status = GetDlgItem(main,TEST_IDC_STATUSBAR);
  ok &= Expect(rebar != NULL && !IsWindowVisible(rebar),
               L"the hidden toolbar is restored");
  ok &= Expect(status != NULL && !IsWindowVisible(status),
               L"the hidden status bar is restored");
  ok &= Expect(MenuChecked(main,IDM_VIEW_WORDWRAP) == TRUE,
               L"the word wrap menu item is checked after restart");
  ok &= Expect(MenuChecked(main,IDM_VIEW_LINENUMBERS) == FALSE,
               L"the line numbers menu item is unchecked after restart");
  ok &= Expect(MenuChecked(main,IDM_VIEW_ALWAYSONTOP) == TRUE,
               L"the always on top menu item is checked after restart");
  ok &= Expect(MenuChecked(main,IDM_VIEW_TOOLBAR) == FALSE,
               L"the toolbar menu item is unchecked after restart");
  ok &= Expect(MenuChecked(main,IDM_VIEW_STATUSBAR) == FALSE,
               L"the status bar menu item is unchecked after restart");
  ok &= Expect(ItCloseApplication(&process,main),
               L"restarted application closes cleanly");
  ItRemoveTree(folder);

  // SaveSettings=0 leaves unrelated settings alone when the window closes.
  if (!ItCreateTestApplication(folder,_countof(folder),
        executable,_countof(executable),L"settings-save-load-off",
        "[notepad2]\r\n[Settings]\r\nSaveSettings=0\r\n"
        "WordWrap=0\r\nWordWrapMode=0\r\nWordWrapIndent=0\r\n"
        "TabWidth=2\r\n")) {
    wprintf(L"FAIL: could not prepare the no-save test application\n");
    return 1;
  }
  swprintf_s(iniFile,_countof(iniFile),L"%ls\\notepad2.ini",folder);

  if (!ItStartTestApplication(folder,executable,L"-n",&process,&main,&editor)) {
    wprintf(L"FAIL: no-save application did not start\n");
    ItRemoveTree(folder);
    return 1;
  }
  ItSendCommand(main,IDM_VIEW_WORDWRAP);
  ok &= Expect(ItEditorWrapMode(editor) == SC_WRAP_WORD,
               L"Word Wrap can be enabled while SaveSettings=0");
  ok &= Expect(ItCloseApplication(&process,main),
               L"no-save application closes cleanly");
  ok &= Expect(ItFileContains(iniFile,"SaveSettings=0"),
               L"closing keeps SaveSettings=0");
  ok &= Expect(ItFileContains(iniFile,"WordWrap=0"),
               L"closing with SaveSettings=0 does not persist WordWrap=1");
  ItRemoveTree(folder);

  return ItFinish();
}
