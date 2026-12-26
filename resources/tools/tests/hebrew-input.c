// Hebrew input integration test.
//
// On a default ANSI document, typing or pasting Hebrew characters cannot be
// represented by the document code page. The editor must promote the document
// to UTF-8 and insert the characters instead of replacing them with '?'.
// Covers both RTL enabled and disabled, typing via WM_CHAR and pasting via
// WM_PASTE, untitled documents, swap with a selection, selection/caret
// preservation, Encoding menu state and saving the promoted document as UTF-8
// without a signature.

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "integration_test.h"
#include "resource.h"

#define HEBREW_WORD L"\x05E9\x05DC\x05D5\x05DD"
#define ANSI_SAMPLE "caf\xE9\r\nline two\r\n"
#define ANSI_SAMPLE_W L"caf\u00E9\r\nline two\r\n"

static BOOL MenuChecked(HWND main,UINT command)
{
  UINT state;

  SendMessageTimeoutW(main,WM_INITMENU,(WPARAM)GetMenu(main),0,
                      SMTO_ABORTIFHUNG,IT_TIMEOUT_MS,NULL);
  state = ItMenuCommandState(main,command);
  return state != 0xFFFFFFFF && (state & MF_CHECKED) != 0;
}

static BOOL WaitForFileEqualsWideUtf8(const WCHAR *path,const WCHAR *expected)
{
  char utf8[1024];
  int bytes = WideCharToMultiByte(CP_UTF8,0,expected,-1,
                                  utf8,sizeof(utf8),NULL,NULL);

  if (bytes <= 0)
    return FALSE;
  return ItWaitForFileEquals(path,utf8,(DWORD)(bytes - 1));
}

static BOOL RunTypingScenario(BOOL rtl)
{
  WCHAR folder[MAX_PATH];
  WCHAR executable[MAX_PATH_LONG];
  WCHAR sample[MAX_PATH_LONG];
  WCHAR tag[64];
  WCHAR arguments[MAX_PATH_LONG];
  PROCESS_INFORMATION process;
  HWND main = NULL;
  HWND editor = NULL;
  const char *ini = rtl ?
    "[notepad2]\r\n[Settings]\r\nSaveSettings=0\r\nRTL=1\r\n"
    "DefaultEncoding=0\r\nTabWidth=2\r\n" :
    "[notepad2]\r\n[Settings]\r\nSaveSettings=0\r\nRTL=0\r\n"
    "DefaultEncoding=0\r\nTabWidth=2\r\n";
  const WCHAR expected[] = L"caf\u00E9\r\nline " HEBREW_WORD L"\r\n";
  int caret;
  BOOL ok = TRUE;

  swprintf_s(tag,_countof(tag),L"hebrew-typing-%ls",rtl ? L"rtl" : L"ltr");
  if (!ItCreateTestApplication(folder,_countof(folder),
        executable,_countof(executable),tag,ini))
    return Expect(FALSE,L"could not prepare the Hebrew typing application");

  swprintf_s(sample,_countof(sample),L"%ls\\ansi.txt",folder);
  if (!ItWriteText(sample,ANSI_SAMPLE)) {
    ItRemoveTree(folder);
    return Expect(FALSE,L"could not write the ANSI sample file");
  }

  swprintf_s(arguments,_countof(arguments),L"-n \"%ls\"",sample);
  if (!ItStartTestApplication(folder,executable,arguments,&process,&main,&editor)) {
    ItRemoveTree(folder);
    return Expect(FALSE,L"Hebrew typing application did not start");
  }

  ok &= Expect(ItWaitForEditorTextEqualsW(editor,ANSI_SAMPLE_W),
               L"ANSI sample loads with its Windows-1252 character");
  ok &= Expect(ItEditorCodepage(editor) != SC_CP_UTF8,
               L"sample starts on the default ANSI code page");
  ok &= Expect(ItEditorHasLayoutRTL(editor) == (rtl != FALSE),
               L"editor layout matches the configured RTL setting");

  ItEditorSetSelection(editor,11,14);
  ItEditorSendTextW(editor,HEBREW_WORD);
  ok &= Expect(ItWaitForEditorTextEqualsW(editor,expected),
               L"Hebrew typing replaces the selection on an ANSI document");
  ok &= Expect(ItWaitForEditorCodepage(editor,SC_CP_UTF8),
               L"Hebrew typing promotes the document to UTF-8");
  ok &= Expect(MenuChecked(main,IDM_ENCODING_UTF8),
               L"Encoding menu shows UTF-8 without a signature");

  caret = WideCharToMultiByte(CP_UTF8,0,
    L"caf\u00E9\r\nline " HEBREW_WORD,-1,NULL,0,NULL,NULL) - 1;
  ok &= Expect(ItEditorSelectionStart(editor) == caret &&
               ItEditorSelectionEnd(editor) == caret,
               L"caret follows the inserted Hebrew text");

  ok &= Expect(ItPostCommand(main,IDM_FILE_SAVE),
               L"Save command is posted for the promoted document");
  ok &= Expect(ItWaitForTitleState(main,L"ansi.txt",FALSE),
               L"saving clears the modified marker");
  ok &= Expect(WaitForFileEqualsWideUtf8(sample,expected),
               L"saved document is UTF-8 without a signature");
  ok &= Expect(ItCloseApplication(&process,main),
               L"typing application closes cleanly");
  ItRemoveTree(folder);
  return ok;
}

static BOOL RunPasteScenario(BOOL rtl)
{
  WCHAR folder[MAX_PATH];
  WCHAR executable[MAX_PATH_LONG];
  WCHAR sample[MAX_PATH_LONG];
  WCHAR tag[64];
  WCHAR arguments[MAX_PATH_LONG];
  PROCESS_INFORMATION process;
  HWND main = NULL;
  HWND editor = NULL;
  const char *ini = rtl ?
    "[notepad2]\r\n[Settings]\r\nSaveSettings=0\r\nRTL=1\r\n"
    "DefaultEncoding=0\r\nTabWidth=2\r\n" :
    "[notepad2]\r\n[Settings]\r\nSaveSettings=0\r\nRTL=0\r\n"
    "DefaultEncoding=0\r\nTabWidth=2\r\n";
  const WCHAR expected[] = L"a" HEBREW_WORD L"c";
  int caret;
  BOOL ok = TRUE;

  swprintf_s(tag,_countof(tag),L"hebrew-paste-%ls",rtl ? L"rtl" : L"ltr");
  if (!ItCreateTestApplication(folder,_countof(folder),
        executable,_countof(executable),tag,ini))
    return Expect(FALSE,L"could not prepare the Hebrew paste application");

  swprintf_s(sample,_countof(sample),L"%ls\\paste.txt",folder);
  if (!ItWriteText(sample,"abc")) {
    ItRemoveTree(folder);
    return Expect(FALSE,L"could not write the paste sample file");
  }

  swprintf_s(arguments,_countof(arguments),L"-n \"%ls\"",sample);
  if (!ItStartTestApplication(folder,executable,arguments,&process,&main,&editor)) {
    ItRemoveTree(folder);
    return Expect(FALSE,L"Hebrew paste application did not start");
  }

  ok &= Expect(ItWaitForEditorTextEqualsW(editor,L"abc"),
               L"paste sample loads as ANSI");
  ok &= Expect(ItEditorCodepage(editor) != SC_CP_UTF8,
               L"paste sample starts on the default ANSI code page");

  ItEditorSetSelection(editor,1,2);
  ok &= Expect(ItSetClipboardText(HEBREW_WORD),
               L"Hebrew text is placed on the clipboard");
  SendMessageW(editor,WM_PASTE,0,0);
  ok &= Expect(ItWaitForEditorTextEqualsW(editor,expected),
               L"Hebrew paste replaces the selection on an ANSI document");
  ok &= Expect(ItWaitForEditorCodepage(editor,SC_CP_UTF8),
               L"Hebrew paste promotes the document to UTF-8");

  caret = WideCharToMultiByte(CP_UTF8,0,L"a" HEBREW_WORD,-1,NULL,0,NULL,NULL) - 1;
  ok &= Expect(ItEditorSelectionStart(editor) == caret &&
               ItEditorSelectionEnd(editor) == caret,
               L"caret follows the pasted Hebrew text");
  ok &= Expect(ItCloseApplicationDiscard(&process,main),
               L"paste application closes cleanly");
  ItRemoveTree(folder);
  return ok;
}

static BOOL RunUntitledScenario(BOOL rtl)
{
  WCHAR folder[MAX_PATH];
  WCHAR executable[MAX_PATH_LONG];
  WCHAR tag[64];
  PROCESS_INFORMATION process;
  HWND main = NULL;
  HWND editor = NULL;
  const char *ini = rtl ?
    "[notepad2]\r\n[Settings]\r\nSaveSettings=0\r\nRTL=1\r\n"
    "DefaultEncoding=0\r\nTabWidth=2\r\n" :
    "[notepad2]\r\n[Settings]\r\nSaveSettings=0\r\nRTL=0\r\n"
    "DefaultEncoding=0\r\nTabWidth=2\r\n";
  BOOL ok = TRUE;

  swprintf_s(tag,_countof(tag),L"hebrew-untitled-%ls",rtl ? L"rtl" : L"ltr");
  if (!ItCreateTestApplication(folder,_countof(folder),
        executable,_countof(executable),tag,ini))
    return Expect(FALSE,L"could not prepare the Hebrew untitled application");

  if (!ItStartTestApplication(folder,executable,L"-n",&process,&main,&editor)) {
    ItRemoveTree(folder);
    return Expect(FALSE,L"Hebrew untitled application did not start");
  }

  ok &= Expect(ItWaitForEditorTextEqualsW(editor,L""),
               L"untitled document starts empty");
  ok &= Expect(ItEditorCodepage(editor) != SC_CP_UTF8,
               L"untitled document starts on the default ANSI code page");
  ok &= Expect(ItEditorHasLayoutRTL(editor) == (rtl != FALSE),
               L"untitled editor layout matches the RTL setting");

  ItEditorSendTextW(editor,HEBREW_WORD);
  ok &= Expect(ItWaitForEditorTextEqualsW(editor,HEBREW_WORD),
               L"Hebrew typing inserts letters into an empty document");
  ok &= Expect(ItWaitForEditorCodepage(editor,SC_CP_UTF8),
               L"Hebrew typing promotes an empty document to UTF-8");
  ok &= Expect(MenuChecked(main,IDM_ENCODING_UTF8),
               L"Encoding menu shows UTF-8 for the promoted untitled document");
  ok &= Expect(ItCloseApplicationDiscard(&process,main),
               L"untitled application closes cleanly");
  ItRemoveTree(folder);
  return ok;
}

static BOOL RunSwapScenario(void)
{
  WCHAR folder[MAX_PATH];
  WCHAR executable[MAX_PATH_LONG];
  WCHAR sample[MAX_PATH_LONG];
  WCHAR arguments[MAX_PATH_LONG];
  WCHAR clipboard[64];
  PROCESS_INFORMATION process;
  HWND main = NULL;
  HWND editor = NULL;
  const WCHAR expected[] = HEBREW_WORD L" two";
  int end;
  BOOL ok = TRUE;

  if (!ItCreateTestApplication(folder,_countof(folder),
        executable,_countof(executable),L"hebrew-swap",
        "[notepad2]\r\n[Settings]\r\nSaveSettings=0\r\nRTL=1\r\n"
        "DefaultEncoding=0\r\nTabWidth=2\r\n"))
    return Expect(FALSE,L"could not prepare the Hebrew swap application");

  swprintf_s(sample,_countof(sample),L"%ls\\swap.txt",folder);
  if (!ItWriteText(sample,"one two")) {
    ItRemoveTree(folder);
    return Expect(FALSE,L"could not write the swap sample file");
  }

  swprintf_s(arguments,_countof(arguments),L"-n \"%ls\"",sample);
  if (!ItStartTestApplication(folder,executable,arguments,&process,&main,&editor)) {
    ItRemoveTree(folder);
    return Expect(FALSE,L"Hebrew swap application did not start");
  }

  ok &= Expect(ItWaitForEditorTextEqualsW(editor,L"one two"),
               L"swap sample loads as ANSI");
  ok &= Expect(ItEditorCodepage(editor) != SC_CP_UTF8,
               L"swap sample starts on the default ANSI code page");
  ItEditorSetSelection(editor,0,3);
  ok &= Expect(ItSetClipboardText(HEBREW_WORD),
               L"Hebrew text is placed on the clipboard for swap");
  ok &= Expect(ItSendCommand(main,IDM_EDIT_SWAP),
               L"Swap command completes on an ANSI selection");
  ok &= Expect(ItWaitForEditorTextEqualsW(editor,expected),
               L"swap inserts Hebrew into the selection without '?'");
  ok &= Expect(ItWaitForEditorCodepage(editor,SC_CP_UTF8),
               L"swap promotes the document to UTF-8");
  end = WideCharToMultiByte(CP_UTF8,0,HEBREW_WORD,-1,NULL,0,NULL,NULL) - 1;
  ok &= Expect(ItEditorSelectionStart(editor) == 0 &&
               ItEditorSelectionEnd(editor) == end,
               L"swap keeps the inserted Hebrew text selected");
  ok &= Expect(ItGetClipboardText(clipboard,_countof(clipboard)) &&
               wcscmp(clipboard,L"one") == 0,
               L"swap places the cut selection on the clipboard");
  ok &= Expect(ItCloseApplicationDiscard(&process,main),
               L"swap application closes cleanly");
  ItRemoveTree(folder);
  return ok;
}

int wmain(void)
{
  WCHAR application[MAX_PATH];
  BOOL ok = TRUE;

  if (!ItFindApplicationPath(application,_countof(application))) {
    wprintf(L"SKIP: application not built (set NP2_TEST_EXE to override)\n");
    return IT_EXIT_SKIP;
  }

  ok &= RunTypingScenario(FALSE);
  ok &= RunTypingScenario(TRUE);
  ok &= RunPasteScenario(FALSE);
  ok &= RunPasteScenario(TRUE);
  ok &= RunUntitledScenario(FALSE);
  ok &= RunUntitledScenario(TRUE);
  ok &= RunSwapScenario();
  return ItFinish();
}
