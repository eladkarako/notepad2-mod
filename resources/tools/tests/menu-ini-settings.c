// Settings menu entries for configuration-only toggles.
//
// Verifies that the RTL setting and the remaining boolean [Settings]/[Settings2]
// options that previously required editing notepad2.ini have checkable entries
// in the Settings menu. The entries reflect the loaded configuration, toggle
// live state, persist the Settings2 keys immediately, and keep RTL in the saved
// settings across a restart.

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "integration_test.h"
#include "resource.h"

static const UINT g_settingsCommands[] = {
  IDM_VIEW_RTL,
  IDM_VIEW_SIMPLEINDENTGUIDES,
  IDM_VIEW_NOHTMLGUESS,
  IDM_VIEW_NOCGIGUESS,
  IDM_VIEW_NOFILEVARIABLES,
  IDM_VIEW_SYSTEMMRU
};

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

static BOOL WaitForIntMessage(HWND window,UINT message,WPARAM wParam,
                              LPARAM lParam,int expected)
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

static BOOL ExpectAllCommandsPresent(HWND main)
{
  size_t i;
  BOOL ok = TRUE;

  for (i = 0; i < _countof(g_settingsCommands); i++) {
    InitMenu(main);
    ok &= Expect(ItMenuCommandState(main,g_settingsCommands[i]) != 0xFFFFFFFF,
                 L"configuration-only setting is present in the Settings menu");
  }
  return ok;
}

static BOOL ExpectAllMenuChecks(HWND main,BOOL checked)
{
  size_t i;

  for (i = 0; i < _countof(g_settingsCommands); i++)
    if (!Expect(WaitForMenuChecked(main,g_settingsCommands[i],checked),
                checked ? L"configuration toggle menu item becomes checked"
                        : L"configuration toggle menu item becomes unchecked"))
      return FALSE;
  return TRUE;
}

static BOOL ExpectSettings2Saved(const WCHAR *iniFile,int value)
{
  static const char *keys[] = {
    "SimpleIndentGuides=0",
    "SimpleIndentGuides=1",
    "NoHTMLGuess=0",
    "NoHTMLGuess=1",
    "NoCGIGuess=0",
    "NoCGIGuess=1",
    "NoFileVariables=0",
    "NoFileVariables=1",
    "ShellUseSystemMRU=0",
    "ShellUseSystemMRU=1"
  };
  size_t base = value ? 1 : 0;
  BOOL ok = TRUE;

  ok &= Expect(ItFileContains(iniFile,keys[0 + base]),
               L"SimpleIndentGuides is saved immediately");
  ok &= Expect(ItFileContains(iniFile,keys[2 + base]),
               L"NoHTMLGuess is saved immediately");
  ok &= Expect(ItFileContains(iniFile,keys[4 + base]),
               L"NoCGIGuess is saved immediately");
  ok &= Expect(ItFileContains(iniFile,keys[6 + base]),
               L"NoFileVariables is saved immediately");
  ok &= Expect(ItFileContains(iniFile,keys[8 + base]),
               L"ShellUseSystemMRU is saved immediately");
  return ok;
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
  BOOL ok = TRUE;

  if (!ItFindApplicationPath(application,_countof(application))) {
    wprintf(L"SKIP: application not built (set NP2_TEST_EXE to override)\n");
    return IT_EXIT_SKIP;
  }
  if (!ItCreateTestApplication(folder,_countof(folder),
        executable,_countof(executable),L"menu-ini-settings",
        "[notepad2]\r\n[Settings]\r\nSaveSettings=1\r\n"
        "ShowLineNumbers=1\r\nShowIndentGuides=1\r\nRTL=1\r\nTabWidth=2\r\n"
        "[Settings2]\r\n"
        "SimpleIndentGuides=1\r\nNoHTMLGuess=1\r\nNoCGIGuess=1\r\n"
        "NoFileVariables=1\r\nShellUseSystemMRU=1\r\n")) {
    wprintf(L"FAIL: could not prepare the test application\n");
    return 1;
  }
  swprintf_s(iniFile,_countof(iniFile),L"%ls\\notepad2.ini",folder);

  if (!ItStartTestApplication(folder,executable,L"-n",&process,&main,&editor)) {
    wprintf(L"FAIL: application did not start\n");
    ItRemoveTree(folder);
    return 1;
  }

  ok &= Expect(ItWaitForEditorLayoutRTL(editor,TRUE),
               L"configured RTL=1 starts the editor right-to-left");
  ok &= Expect((GetWindowLongPtrW(main,GWL_EXSTYLE) & WS_EX_LAYOUTRTL) == 0,
               L"the main window stays unmirrored");
  ok &= Expect((int)SendMessageW(editor,SCI_GETINDENTATIONGUIDES,0,0) ==
               SC_IV_REAL,
               L"SimpleIndentGuides=1 starts with real indentation guides");
  ok &= ExpectAllCommandsPresent(main);
  ok &= ExpectAllMenuChecks(main,TRUE);
  ok &= Expect(ItFileContains(iniFile,"RTL=1"),
               L"configured RTL=1 is read from the settings file");

  // Toggle every new settings entry off and check live state plus persistence.
  {
    size_t i;
    for (i = 0; i < _countof(g_settingsCommands); i++)
      ok &= Expect(ItSendCommand(main,g_settingsCommands[i]),
                   L"configuration toggle command is accepted");
  }
  ok &= Expect(ItWaitForEditorLayoutRTL(editor,FALSE),
               L"the RTL menu command switches the editor to left-to-right");
  ok &= Expect(WaitForIntMessage(editor,SCI_GETINDENTATIONGUIDES,0,0,
                                 SC_IV_LOOKBOTH),
               L"disabling SimpleIndentGuides restores full indentation guides");
  ok &= ExpectAllMenuChecks(main,FALSE);
  ok &= ExpectSettings2Saved(iniFile,0);

  // Toggle back on to cover the off-to-on direction from the menu.
  {
    size_t i;
    for (i = 0; i < _countof(g_settingsCommands); i++)
      ok &= Expect(ItSendCommand(main,g_settingsCommands[i]),
                   L"configuration toggle command is accepted");
  }
  ok &= Expect(ItWaitForEditorLayoutRTL(editor,TRUE),
               L"the RTL menu command switches the editor back to RTL");
  ok &= Expect(WaitForIntMessage(editor,SCI_GETINDENTATIONGUIDES,0,0,
                                 SC_IV_REAL),
               L"enabling SimpleIndentGuides uses real indentation guides");
  ok &= ExpectAllMenuChecks(main,TRUE);
  ok &= ExpectSettings2Saved(iniFile,1);

  // Leave every toggle off, then close so RTL is written to [Settings].
  {
    size_t i;
    for (i = 0; i < _countof(g_settingsCommands); i++)
      ok &= Expect(ItSendCommand(main,g_settingsCommands[i]),
                   L"configuration toggle command is accepted");
  }
  ok &= Expect(ItWaitForEditorLayoutRTL(editor,FALSE),
               L"the RTL menu command leaves the editor left-to-right");
  ok &= Expect(ItCloseApplication(&process,main),
               L"application closes cleanly");
  ok &= Expect(ItFileContains(iniFile,"RTL=0"),
               L"the RTL menu command updates the saved RTL setting");
  ok &= Expect(ItFileContains(iniFile,"ShowIndentGuides=1"),
               L"closing still saves the rest of the display settings");

  // Restart with the saved settings and verify the menu states and effects.
  if (!ItStartTestApplication(folder,executable,L"-n",&process,&main,&editor)) {
    wprintf(L"FAIL: application did not restart\n");
    ItRemoveTree(folder);
    return 1;
  }
  ok &= Expect(!ItEditorHasLayoutRTL(editor),
               L"saved RTL=0 starts the editor left-to-right");
  ok &= Expect((int)SendMessageW(editor,SCI_GETINDENTATIONGUIDES,0,0) ==
               SC_IV_LOOKBOTH,
               L"saved SimpleIndentGuides=0 keeps full indentation guides");
  ok &= ExpectAllCommandsPresent(main);
  ok &= ExpectAllMenuChecks(main,FALSE);

  ok &= Expect(ItCloseApplication(&process,main),
               L"restarted application closes cleanly");
  ItRemoveTree(folder);
  return ItFinish();
}
