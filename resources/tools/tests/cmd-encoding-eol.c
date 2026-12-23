// Command line encoding and line ending integration test.
//
// Checks the command line encoding and EOL flags as well as the matching
// Encoding and Line Endings menu commands on an untitled document.

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "integration_test.h"
#include "resource.h"

static BOOL StartWithFlags(const WCHAR *folder,const WCHAR *executable,
                           const WCHAR *flags,PROCESS_INFORMATION *process,
                           HWND *main,HWND *editor)
{
  WCHAR arguments[128];

  swprintf_s(arguments,_countof(arguments),L"-n %ls",flags);
  return ItStartTestApplication(folder,executable,arguments,process,main,editor);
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
        executable,_countof(executable),L"cmd-encoding-eol",
        "[notepad2]\r\n[Settings]\r\nSaveSettings=0\r\n"
        "DefaultEncoding=0\r\nDefaultEOLMode=0\r\nTabWidth=2\r\n")) {
    wprintf(L"FAIL: could not prepare the test application\n");
    return 1;
  }

  // ANSI encoding and CRLF line endings from the command line.
  ok &= Expect(StartWithFlags(folder,executable,L"-a -crlf",&process,&main,&editor),
               L"application starts with -a -crlf");
  ok &= Expect(ItWaitForEditorCodepage(editor,0) ||
               ItEditorCodepage(editor) != SC_CP_UTF8,
               L"-a keeps the ANSI code page");
  ok &= Expect(ItWaitForEditorEolMode(editor,SC_EOL_CRLF),
               L"-crlf sets the CRLF line ending mode");
  ok &= Expect(ItCloseApplication(&process,main),
               L"ANSI CRLF application closes cleanly");

  // UTF-8 encoding and LF line endings from the command line.
  ok &= Expect(StartWithFlags(folder,executable,L"-utf8 -lf",&process,&main,&editor),
               L"application starts with -utf8 -lf");
  ok &= Expect(ItWaitForEditorCodepage(editor,SC_CP_UTF8),
               L"-utf8 switches the editor to UTF-8");
  ok &= Expect(ItWaitForEditorEolMode(editor,SC_EOL_LF),
               L"-lf sets the LF line ending mode");
  ItSendCommand(main,IDM_LINEENDINGS_CR);
  ok &= Expect(ItWaitForEditorEolMode(editor,SC_EOL_CR),
               L"the Line Endings CR command sets CR mode");
  ItSendCommand(main,IDM_LINEENDINGS_CRLF);
  ok &= Expect(ItWaitForEditorEolMode(editor,SC_EOL_CRLF),
               L"the Line Endings CR+LF command sets CRLF mode");
  ItSendCommand(main,IDM_LINEENDINGS_LF);
  ok &= Expect(ItWaitForEditorEolMode(editor,SC_EOL_LF),
               L"the Line Endings LF command sets LF mode");
  ItSendCommand(main,IDM_ENCODING_ANSI);
  ok &= Expect(ItWaitForEditorCodepage(editor,0) ||
               ItEditorCodepage(editor) != SC_CP_UTF8,
               L"the Encoding ANSI command switches away from UTF-8");
  ItSendCommand(main,IDM_ENCODING_UTF8SIGN);
  ok &= Expect(ItWaitForEditorCodepage(editor,SC_CP_UTF8),
               L"the Encoding UTF-8 with signature command switches to UTF-8");
  ok &= Expect(ItCloseApplication(&process,main),
               L"UTF-8 LF application closes cleanly");

  // Unicode, Unicode BE and UTF-8 with signature command line flags.
  ok &= Expect(StartWithFlags(folder,executable,L"-unicode -cr",&process,&main,&editor),
               L"application starts with -unicode -cr");
  ok &= Expect(ItWaitForEditorCodepage(editor,SC_CP_UTF8),
               L"-unicode selects the Unicode editor code page");
  ok &= Expect(ItWaitForEditorEolMode(editor,SC_EOL_CR),
               L"-cr sets the CR line ending mode");
  ok &= Expect(ItCloseApplication(&process,main),
               L"Unicode CR application closes cleanly");

  ok &= Expect(StartWithFlags(folder,executable,L"-unicodebe -crlf",&process,&main,&editor),
               L"application starts with -unicodebe -crlf");
  ok &= Expect(ItWaitForEditorCodepage(editor,SC_CP_UTF8),
               L"-unicodebe selects the Unicode editor code page");
  ok &= Expect(ItWaitForEditorEolMode(editor,SC_EOL_CRLF),
               L"-crlf sets the CRLF line ending mode for Unicode BE");
  ok &= Expect(ItCloseApplication(&process,main),
               L"Unicode BE CRLF application closes cleanly");

  ok &= Expect(StartWithFlags(folder,executable,L"-utf8sig -lf",&process,&main,&editor),
               L"application starts with -utf8sig -lf");
  ok &= Expect(ItWaitForEditorCodepage(editor,SC_CP_UTF8),
               L"-utf8sig selects the UTF-8 editor code page");
  ok &= Expect(ItWaitForEditorEolMode(editor,SC_EOL_LF),
               L"-lf sets the LF line ending mode for UTF-8 signature");
  ok &= Expect(ItCloseApplication(&process,main),
               L"UTF-8 signature LF application closes cleanly");

  ok &= Expect(StartWithFlags(folder,executable,L"-w -cr",&process,&main,&editor),
               L"application starts with the -w encoding alias");
  ok &= Expect(ItWaitForEditorCodepage(editor,SC_CP_UTF8),
               L"-w selects the Unicode editor code page");
  ok &= Expect(ItWaitForEditorEolMode(editor,SC_EOL_CR),
               L"-w keeps the CR line ending mode");
  ok &= Expect(ItCloseApplication(&process,main),
               L"Unicode alias application closes cleanly");

  ItRemoveTree(folder);
  return ItFinish();
}
