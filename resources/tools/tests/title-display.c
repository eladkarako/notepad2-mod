// Window title display integration test.
//
// Opens a file and checks the four title display modes: file name only, file
// name with path, full path and selection excerpt. Also checks the read-only
// suffix and the modified marker.

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "integration_test.h"
#include "resource.h"

static BOOL TitleContains(HWND main,const WCHAR *needle)
{
  WCHAR title[512];

  title[0] = L'\0';
  GetWindowTextW(main,title,_countof(title));
  return wcsstr(title,needle) != NULL;
}

static BOOL WaitForTitleContains(HWND main,const WCHAR *needle)
{
  DWORD waited = 0;

  for (;;) {
    if (TitleContains(main,needle))
      return TRUE;
    if (waited >= IT_TIMEOUT_MS)
      return FALSE;
    Sleep(50);
    waited += 50;
  }
}

static BOOL WaitForTitleNotContains(HWND main,const WCHAR *needle)
{
  DWORD waited = 0;

  for (;;) {
    if (!TitleContains(main,needle))
      return TRUE;
    if (waited >= IT_TIMEOUT_MS)
      return FALSE;
    Sleep(50);
    waited += 50;
  }
}

static BOOL WaitForTitleState(HWND main,const WCHAR *needle,BOOL modified)
{
  DWORD waited = 0;
  WCHAR title[512];

  for (;;) {
    title[0] = L'\0';
    GetWindowTextW(main,title,_countof(title));
    if (wcsstr(title,needle) != NULL && (title[0] == L'*') == modified)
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
  WCHAR filePath[MAX_PATH_LONG];
  WCHAR arguments[MAX_PATH_LONG];
  WCHAR title[512];
  PROCESS_INFORMATION process;
  HWND main = NULL;
  HWND editor = NULL;
  DWORD attributes;
  BOOL ok = TRUE;

  if (!ItFindApplicationPath(application,_countof(application))) {
    wprintf(L"SKIP: application not built (set NP2_TEST_EXE to override)\n");
    return IT_EXIT_SKIP;
  }
  if (!ItCreateTestApplication(folder,_countof(folder),
        executable,_countof(executable),L"title-display",
        "[notepad2]\r\n[Settings]\r\nSaveSettings=0\r\n"
        "PathNameFormat=0\r\nTabWidth=2\r\n")) {
    wprintf(L"FAIL: could not prepare the test application\n");
    return 1;
  }
  swprintf_s(filePath,_countof(filePath),L"%ls\\sample.txt",folder);
  if (!ItWriteText(filePath,"excerpt line\r\nsecond line\r\n")) {
    wprintf(L"FAIL: could not create the sample file\n");
    ItRemoveTree(folder);
    return 1;
  }
  swprintf_s(arguments,_countof(arguments),L"-n \"%ls\"",filePath);

  if (!ItStartTestApplication(folder,executable,arguments,&process,&main,&editor)) {
    wprintf(L"FAIL: application did not start\n");
    ItRemoveTree(folder);
    return 1;
  }

  ok &= Expect(ItWaitForEditorTextEquals(editor,
                 "excerpt line\r\nsecond line\r\n"),
               L"sample file is loaded into the editor");
  ok &= Expect(WaitForTitleContains(main,L"sample"),
               L"the title shows the loaded file name");
  ok &= Expect(TitleContains(main,L"Notepad2-mod"),
               L"the title ends with the application name");
  ok &= Expect(!TitleContains(main,folder) && !TitleContains(main,L" ["),
               L"file name only mode omits the directory");
  ok &= Expect(!TitleContains(main,L"* ") &&
               !TitleContains(main,L"(Read Only)"),
               L"a freshly loaded writable file has no prefix or suffix");

  ItSendCommand(main,IDM_VIEW_SHOWFILENAMEFIRST);
  ok &= Expect(WaitForTitleContains(main,folder),
               L"file name first mode adds the directory");
  ok &= Expect(TitleContains(main,L" [") && TitleContains(main,L"]"),
               L"file name first mode brackets the directory");
  ok &= Expect(TitleContains(main,L"sample"),
               L"file name first mode keeps the file name");

  ItSendCommand(main,IDM_VIEW_SHOWFULLPATH);
  ok &= Expect(WaitForTitleContains(main,filePath),
               L"full path mode shows the complete path");
  ok &= Expect(!TitleContains(main,L" ["),
               L"full path mode does not bracket the directory");

  ItSendCommand(main,IDM_VIEW_SHOWFILENAMEONLY);
  ok &= Expect(WaitForTitleNotContains(main,folder),
               L"file name only mode removes the directory again");
  ok &= Expect(TitleContains(main,L"sample"),
               L"file name only mode keeps the file name");

  ItEditorSetSelection(editor,0,12);
  ItSendCommand(main,IDM_VIEW_SHOWEXCERPT);
  ok &= Expect(WaitForTitleContains(main,L"\"excerpt line\""),
               L"excerpt mode shows the selected text in quotes");
  ok &= Expect(!TitleContains(main,folder),
               L"excerpt mode replaces the file path");
  ok &= Expect(!TitleContains(main,L"sample"),
               L"excerpt mode replaces the file name");

  ItSendCommand(main,CMD_TOGGLETITLE);
  ok &= Expect(WaitForTitleContains(main,L"\"excerpt line\""),
               L"toggle excerpt enables the selection excerpt");
  ItEditorSetCaret(editor,0);
  ItSendCommand(main,CMD_TOGGLETITLE);
  ok &= Expect(WaitForTitleContains(main,L"sample"),
               L"toggle excerpt without a selection restores the file name");
  ok &= Expect(WaitForTitleNotContains(main,L"excerpt line"),
               L"toggle excerpt without a selection clears the excerpt");

  ItSendCommand(main,IDM_VIEW_SHOWFILENAMEONLY);
  ok &= Expect(WaitForTitleNotContains(main,L"excerpt line"),
               L"switching back clears the title excerpt");
  ok &= Expect(TitleContains(main,L"sample"),
               L"switching back restores the file name");

  ItSendCommand(main,IDM_FILE_READONLY);
  ok &= Expect(WaitForTitleContains(main,L"(Read Only)"),
               L"toggling read-only adds the read-only suffix");
  attributes = GetFileAttributesW(filePath);
  ok &= Expect(attributes != INVALID_FILE_ATTRIBUTES &&
               (attributes & FILE_ATTRIBUTE_READONLY) != 0,
               L"toggling read-only sets the file attribute");
  ItSendCommand(main,IDM_FILE_READONLY);
  ok &= Expect(WaitForTitleNotContains(main,L"(Read Only)"),
               L"toggling read-only off removes the suffix");
  attributes = GetFileAttributesW(filePath);
  ok &= Expect(attributes != INVALID_FILE_ATTRIBUTES &&
               (attributes & FILE_ATTRIBUTE_READONLY) == 0,
               L"toggling read-only off clears the file attribute");

  ItSetEditorText(editor,"changed text\r\n");
  ok &= Expect(WaitForTitleState(main,L"sample",TRUE),
               L"modifying the document adds the modified marker");
  GetWindowTextW(main,title,_countof(title));
  ok &= Expect(title[0] == L'*' && title[1] == L' ',
               L"the modified marker is a leading asterisk and space");

  ok &= Expect(ItCloseApplicationDiscard(&process,main),
               L"application closes cleanly");
  ItRemoveTree(folder);
  return ItFinish();
}
