// Program-wide DPI scaling integration test.
//
// Checks the DPI Scaling dialog range validation, live editor/margin scaling,
// saving the setting, restoring it on the next start, returning to 100%, and
// clamping out-of-range values loaded from the settings file.

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include "integration_test.h"
#include "resource.h"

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

static int EditorTextHeight(HWND editor)
{
  return (int)SendMessageW(editor,SCI_TEXTHEIGHT,0,0);
}

static BOOL WaitForTextHeightScale(HWND editor,int baseHeight,BOOL scaled)
{
  DWORD waited = 0;

  for (;;) {
    int height = EditorTextHeight(editor);
    if (scaled ? height >= baseHeight + baseHeight / 3 : height == baseHeight)
      return TRUE;
    if (waited >= IT_TIMEOUT_MS)
      return FALSE;
    Sleep(50);
    waited += 50;
  }
}

static int EditorMarginWidth(HWND editor)
{
  return (int)SendMessageW(editor,SCI_GETMARGINWIDTHN,1,0);
}

static BOOL OpenDpiDialog(HWND main,DWORD pid,HWND *dialog)
{
  if (!ItPostCommand(main,IDM_VIEW_DPISCALE))
    return FALSE;
  if (!ItWaitForDialog(pid,dialog))
    return FALSE;
  return ItWaitForDialogText(*dialog,L"DPI Scaling");
}

static BOOL DialogShowsScale(HWND dialog,const WCHAR *expected)
{
  WCHAR text[64] = L"";

  if (!ItGetDialogItemText(dialog,100,text,_countof(text)))
    return FALSE;
  return lstrcmpW(text,expected) == 0;
}

static BOOL SubmitDialog(HWND dialog)
{
  return PostMessageW(dialog,WM_COMMAND,IDOK,0) != 0;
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
  int baseHeight;
  BOOL ok = TRUE;

  if (!ItFindApplicationPath(application,_countof(application))) {
    wprintf(L"SKIP: application not built (set NP2_TEST_EXE to override)\n");
    return IT_EXIT_SKIP;
  }

  if (!ItCreateTestApplication(folder,_countof(folder),
        executable,_countof(executable),L"dpi-scale-main",
        "[notepad2]\r\n[Settings]\r\nSaveSettings=1\r\n"
        "ShowSelectionMargin=1\r\nShowLineNumbers=1\r\nTabWidth=2\r\n"
        "[Settings2]\r\nDpiScale=100\r\n")) {
    wprintf(L"FAIL: could not prepare the test application\n");
    return 1;
  }
  swprintf_s(iniFile,_countof(iniFile),L"%ls\\notepad2.ini",folder);

  if (!ItStartTestApplication(folder,executable,L"-n",&process,&main,&editor)) {
    wprintf(L"FAIL: application did not start\n");
    ItRemoveTree(folder);
    return 1;
  }

  baseHeight = EditorTextHeight(editor);
  ok &= Expect(baseHeight > 0,L"editor reports a positive text height at 100%");
  ok &= Expect(EditorMarginWidth(editor) == 16,
               L"selection margin starts at 16 pixels at 100%");

  ok &= Expect(OpenDpiDialog(main,process.dwProcessId,&dialog),
               L"Settings > DPI Scaling opens its dialog");
  if (dialog != NULL) {
    ok &= Expect(DialogShowsScale(dialog,L"100"),
                 L"dialog starts with the current 100% scale");

    ok &= Expect(ItSetDialogItemText(dialog,100,L"49") && SubmitDialog(dialog),
                 L"below-minimum scale is submitted");
    Sleep(150);
    ok &= Expect(IsWindow(dialog),
                 L"dialog rejects scales below 50%");

    ok &= Expect(ItSetDialogItemText(dialog,100,L"301") && SubmitDialog(dialog),
                 L"above-maximum scale is submitted");
    Sleep(150);
    ok &= Expect(IsWindow(dialog),
                 L"dialog rejects scales above 300%");

    ok &= Expect(ItSetDialogItemText(dialog,100,L"150"),
                 L"dialog accepts an edited percentage");
    ok &= Expect(ItCloseDialog(dialog,IDOK),L"dialog accepts 150%");
  }
  else
    ok &= Expect(FALSE,L"DPI dialog handle is available");

  ok &= Expect(WaitForIntMessage(editor,SCI_GETMARGINWIDTHN,1,0,24),
               L"selection margin scales to 24 pixels at 150%");
  ok &= Expect(WaitForTextHeightScale(editor,baseHeight,TRUE),
               L"editor text height scales by 150% immediately");

  ok &= Expect(ItCloseApplication(&process,main),
               L"application closes and saves DpiScale=150");
  ok &= Expect(ItFileContains(iniFile,"DpiScale=150"),
               L"saved settings contain DpiScale=150");

  if (!ItStartTestApplication(folder,executable,L"-n",&process,&main,&editor)) {
    wprintf(L"FAIL: application did not restart\n");
    ItRemoveTree(folder);
    return 1;
  }
  ok &= Expect(WaitForIntMessage(editor,SCI_GETMARGINWIDTHN,1,0,24) &&
               WaitForTextHeightScale(editor,baseHeight,TRUE),
               L"saved 150% scale is restored at startup");

  ok &= Expect(OpenDpiDialog(main,process.dwProcessId,&dialog),
               L"DPI dialog reopens after restart");
  if (dialog != NULL) {
    ok &= Expect(DialogShowsScale(dialog,L"150"),
                 L"reopened dialog reports the saved 150% scale");
    ok &= Expect(ItSetDialogItemText(dialog,100,L"100") &&
                 ItCloseDialog(dialog,IDOK),
                 L"dialog returns to the default 100% scale");
  }
  ok &= Expect(WaitForIntMessage(editor,SCI_GETMARGINWIDTHN,1,0,16) &&
               WaitForTextHeightScale(editor,baseHeight,FALSE),
               L"editor and margin return to their 100% sizes");
  ok &= Expect(ItCloseApplication(&process,main),
               L"application closes cleanly after returning to 100%");
  ItRemoveTree(folder);

  // Out-of-range settings are clamped when loaded.
  if (!ItCreateTestApplication(folder,_countof(folder),
        executable,_countof(executable),L"dpi-scale-high",
        "[notepad2]\r\n[Settings]\r\nSaveSettings=0\r\n"
        "ShowSelectionMargin=1\r\nShowLineNumbers=1\r\nTabWidth=2\r\n"
        "[Settings2]\r\nDpiScale=999\r\n")) {
    wprintf(L"FAIL: could not prepare the high-scale application\n");
    return 1;
  }
  if (!ItStartTestApplication(folder,executable,L"-n",&process,&main,&editor)) {
    wprintf(L"FAIL: high-scale application did not start\n");
    ItRemoveTree(folder);
    return 1;
  }
  ok &= Expect(WaitForIntMessage(editor,SCI_GETMARGINWIDTHN,1,0,48),
               L"scale above 300% is clamped to 300%");
  ok &= Expect(OpenDpiDialog(main,process.dwProcessId,&dialog),
               L"DPI dialog opens for clamped high scale");
  if (dialog != NULL) {
    ok &= Expect(DialogShowsScale(dialog,L"300"),
                 L"dialog shows the clamped 300% high scale");
    ok &= Expect(ItCloseDialog(dialog,IDCANCEL),L"high scale dialog closes");
  }
  ok &= Expect(ItCloseApplication(&process,main),
               L"high-scale application closes cleanly");
  ItRemoveTree(folder);

  if (!ItCreateTestApplication(folder,_countof(folder),
        executable,_countof(executable),L"dpi-scale-low",
        "[notepad2]\r\n[Settings]\r\nSaveSettings=0\r\n"
        "ShowSelectionMargin=1\r\nShowLineNumbers=1\r\nTabWidth=2\r\n"
        "[Settings2]\r\nDpiScale=10\r\n")) {
    wprintf(L"FAIL: could not prepare the low-scale application\n");
    return 1;
  }
  if (!ItStartTestApplication(folder,executable,L"-n",&process,&main,&editor)) {
    wprintf(L"FAIL: low-scale application did not start\n");
    ItRemoveTree(folder);
    return 1;
  }
  ok &= Expect(WaitForIntMessage(editor,SCI_GETMARGINWIDTHN,1,0,8),
               L"scale below 50% is clamped to 50%");
  ok &= Expect(OpenDpiDialog(main,process.dwProcessId,&dialog),
               L"DPI dialog opens for clamped low scale");
  if (dialog != NULL) {
    ok &= Expect(DialogShowsScale(dialog,L"50"),
                 L"dialog shows the clamped 50% low scale");
    ok &= Expect(ItCloseDialog(dialog,IDCANCEL),L"low scale dialog closes");
  }
  ok &= Expect(ItCloseApplication(&process,main),
               L"low-scale application closes cleanly");
  ItRemoveTree(folder);

  return ItFinish();
}
