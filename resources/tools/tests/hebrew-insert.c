// Hebrew insertion integration test.
//
// Date-time formats and file name/path insertion used to convert Unicode text
// to the ANSI code page, replacing Hebrew locale names and paths with '?'.
// The insertion commands must promote an ANSI document to UTF-8 instead and
// preserve the Hebrew text, including when saving the promoted document.

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "integration_test.h"
#include "resource.h"

#define HEBREW_DAY L"\x05D9\x05D5\x05DD"
#define HEBREW_DATE L"\x05EA\x05D0\x05E8\x05D9\x05DA"
#define HEBREW_NAME L"\x05E9\x05DC\x05D5\x05DD"

static BOOL MenuChecked(HWND main,UINT command)
{
  UINT state;

  SendMessageTimeoutW(main,WM_INITMENU,(WPARAM)GetMenu(main),0,
                      SMTO_ABORTIFHUNG,IT_TIMEOUT_MS,NULL);
  state = ItMenuCommandState(main,command);
  return state != 0xFFFFFFFF && (state & MF_CHECKED) != 0;
}

static void FormatHebrewShort(const SYSTEMTIME *st,WCHAR *out,int count)
{
  swprintf_s(out,(size_t)count,L"%ls %04u-%02u-%02u",
             HEBREW_DAY,st->wYear,st->wMonth,st->wDay);
}

static void FormatHebrewLong(const SYSTEMTIME *st,WCHAR *out,int count)
{
  swprintf_s(out,(size_t)count,L"%ls %04u-%02u-%02u",
             HEBREW_DATE,st->wYear,st->wMonth,st->wDay);
}

static BOOL EditorTextEqualsAny(HWND editor,const WCHAR *first,
                                const WCHAR *second)
{
  return ItEditorTextEqualsW(editor,first) ||
         (second != NULL && ItEditorTextEqualsW(editor,second));
}

static BOOL FileEqualsWideUtf8(const WCHAR *path,const WCHAR *expected)
{
  char utf8[1024];
  int bytes = WideCharToMultiByte(CP_UTF8,0,expected,-1,
                                  utf8,sizeof(utf8),NULL,NULL);

  if (bytes <= 0)
    return FALSE;
  return ItFileEquals(path,utf8,(DWORD)(bytes - 1));
}

static BOOL WaitForFileEqualsWideUtf8Any(const WCHAR *path,const WCHAR *first,
                                         const WCHAR *second)
{
  DWORD waited = 0;

  for (;;) {
    if (FileEqualsWideUtf8(path,first) ||
        (second != NULL && FileEqualsWideUtf8(path,second)))
      return TRUE;
    if (waited >= IT_TIMEOUT_MS)
      return FALSE;
    Sleep(50);
    waited += 50;
  }
}

static BOOL WaitForEditorTextEqualsAny(HWND editor,const WCHAR *first,
                                       const WCHAR *second)
{
  DWORD waited = 0;

  for (;;) {
    if (EditorTextEqualsAny(editor,first,second))
      return TRUE;
    if (waited >= IT_TIMEOUT_MS)
      return FALSE;
    Sleep(50);
    waited += 50;
  }
}

static BOOL RunDateScenario(void)
{
  WCHAR folder[MAX_PATH];
  WCHAR executable[MAX_PATH_LONG];
  WCHAR iniFile[MAX_PATH_LONG];
  WCHAR sample[MAX_PATH_LONG];
  WCHAR arguments[MAX_PATH_LONG];
  PROCESS_INFORMATION process;
  HWND main = NULL;
  HWND editor = NULL;
  SYSTEMTIME before;
  SYSTEMTIME after;
  WCHAR shortBefore[256];
  WCHAR shortAfter[256];
  WCHAR longBefore[256];
  WCHAR longAfter[256];
  WCHAR fullShortBefore[300];
  WCHAR fullShortAfter[300];
  WCHAR fullLongBefore[300];
  WCHAR fullLongAfter[300];
  static const WCHAR iniText[] =
    L"[notepad2]\r\n[Settings]\r\nSaveSettings=0\r\nDefaultEncoding=0\r\n"
    L"RTL=0\r\nShowStatusbar=1\r\n[Settings2]\r\n"
    L"DateTimeShort='" HEBREW_DAY L"' yyyy-MM-dd\r\n"
    L"DateTimeLong='" HEBREW_DATE L"' yyyy-MM-dd\r\n";
  BOOL ok = TRUE;

  if (!ItCreateTestApplication(folder,_countof(folder),
        executable,_countof(executable),L"hebrew-date",NULL))
    return Expect(FALSE,L"could not prepare the Hebrew date application");

  swprintf_s(iniFile,_countof(iniFile),L"%ls\\notepad2.ini",folder);
  if (!ItWriteUnicodeFile(iniFile,iniText)) {
    ItRemoveTree(folder);
    return Expect(FALSE,L"could not write the Unicode date settings file");
  }

  swprintf_s(sample,_countof(sample),L"%ls\\date.txt",folder);
  if (!ItWriteText(sample,"Date: ")) {
    ItRemoveTree(folder);
    return Expect(FALSE,L"could not write the date sample file");
  }

  swprintf_s(arguments,_countof(arguments),L"-n \"%ls\"",sample);
  if (!ItStartTestApplication(folder,executable,arguments,&process,&main,&editor)) {
    ItRemoveTree(folder);
    return Expect(FALSE,L"Hebrew date application did not start");
  }

  ok &= Expect(ItWaitForEditorTextEqualsW(editor,L"Date: "),
               L"date sample loads as ANSI");
  ok &= Expect(ItEditorCodepage(editor) != SC_CP_UTF8,
               L"date sample starts on the default ANSI code page");

  ItEditorSetCaret(editor,6);
  GetLocalTime(&before);
  FormatHebrewShort(&before,shortBefore,_countof(shortBefore));
  swprintf_s(fullShortBefore,_countof(fullShortBefore),L"Date: %ls",shortBefore);
  ok &= Expect(ItSendCommand(main,IDM_EDIT_INSERT_SHORTDATE),
               L"Insert Short Date command completes");
  GetLocalTime(&after);
  FormatHebrewShort(&after,shortAfter,_countof(shortAfter));
  swprintf_s(fullShortAfter,_countof(fullShortAfter),L"Date: %ls",shortAfter);
  ok &= Expect(WaitForEditorTextEqualsAny(editor,fullShortBefore,fullShortAfter),
               L"short date inserts the Hebrew locale name");
  ok &= Expect(ItWaitForEditorCodepage(editor,SC_CP_UTF8),
               L"short date insertion promotes the document to UTF-8");
  ok &= Expect(MenuChecked(main,IDM_ENCODING_UTF8),
               L"Encoding menu shows UTF-8 after date insertion");

  ok &= Expect(ItPostCommand(main,IDM_FILE_SAVE),
               L"Save command is posted after date insertion");
  ok &= Expect(ItWaitForTitleState(main,L"date.txt",FALSE),
               L"saving the date document clears the modified marker");
  ok &= Expect(WaitForFileEqualsWideUtf8Any(sample,fullShortBefore,fullShortAfter),
               L"saved date document keeps the Hebrew text in UTF-8");

  ItSelectAll(editor);
  GetLocalTime(&before);
  FormatHebrewLong(&before,longBefore,_countof(longBefore));
  swprintf_s(fullLongBefore,_countof(fullLongBefore),L"%ls",longBefore);
  ok &= Expect(ItSendCommand(main,IDM_EDIT_INSERT_LONGDATE),
               L"Insert Long Date command completes");
  GetLocalTime(&after);
  FormatHebrewLong(&after,longAfter,_countof(longAfter));
  swprintf_s(fullLongAfter,_countof(fullLongAfter),L"%ls",longAfter);
  ok &= Expect(WaitForEditorTextEqualsAny(editor,fullLongBefore,fullLongAfter),
               L"long date replaces the selection with the Hebrew locale name");
  ok &= Expect(ItWaitForEditorCodepage(editor,SC_CP_UTF8),
               L"long date insertion keeps the document in UTF-8");

  ok &= Expect(ItCloseApplicationDiscard(&process,main),
               L"date application closes cleanly");
  ItRemoveTree(folder);
  return ok;
}

static BOOL RunFilenameScenario(void)
{
  WCHAR folder[MAX_PATH];
  WCHAR executable[MAX_PATH_LONG];
  WCHAR sample[MAX_PATH_LONG];
  WCHAR arguments[MAX_PATH_LONG];
  PROCESS_INFORMATION process;
  HWND main = NULL;
  HWND editor = NULL;
  BOOL ok = TRUE;

  if (!ItCreateTestApplication(folder,_countof(folder),
        executable,_countof(executable),L"hebrew-filename",
        "[notepad2]\r\n[Settings]\r\nSaveSettings=0\r\n"
        "DefaultEncoding=0\r\nRTL=1\r\nTabWidth=2\r\n"))
    return Expect(FALSE,L"could not prepare the Hebrew filename application");

  swprintf_s(sample,_countof(sample),L"%ls\\" HEBREW_NAME L".txt",folder);
  if (!ItWriteText(sample,"Name: ")) {
    ItRemoveTree(folder);
    return Expect(FALSE,L"could not write the Hebrew filename sample");
  }

  swprintf_s(arguments,_countof(arguments),L"-n \"%ls\"",sample);
  if (!ItStartTestApplication(folder,executable,arguments,&process,&main,&editor)) {
    ItRemoveTree(folder);
    return Expect(FALSE,L"Hebrew filename application did not start");
  }

  ok &= Expect(ItWaitForEditorTextEqualsW(editor,L"Name: "),
               L"Hebrew filename sample loads as ANSI");
  ok &= Expect(ItEditorCodepage(editor) != SC_CP_UTF8,
               L"filename sample starts on the default ANSI code page");
  ok &= Expect(ItEditorHasLayoutRTL(editor),
               L"filename application uses the RTL layout");

  ItEditorSetCaret(editor,6);
  ok &= Expect(ItSendCommand(main,IDM_EDIT_INSERT_FILENAME),
               L"Insert Filename command completes");
  ok &= Expect(ItWaitForEditorTextContainsW(editor,HEBREW_NAME),
               L"filename insertion keeps the Hebrew file name");
  ok &= Expect(!ItEditorTextContains(editor,"?"),
               L"filename insertion does not replace Hebrew with '?'");
  ok &= Expect(ItWaitForEditorCodepage(editor,SC_CP_UTF8),
               L"filename insertion promotes the document to UTF-8");
  ok &= Expect(MenuChecked(main,IDM_ENCODING_UTF8),
               L"Encoding menu shows UTF-8 after filename insertion");

  ItSelectAll(editor);
  ok &= Expect(ItSendCommand(main,IDM_EDIT_INSERT_PATHNAME),
               L"Insert Pathname command completes");
  ok &= Expect(ItWaitForEditorTextContainsW(editor,HEBREW_NAME L".txt"),
               L"pathname insertion keeps the Hebrew path");
  ok &= Expect(!ItEditorTextContains(editor,"?"),
               L"pathname insertion does not replace Hebrew with '?'");

  ok &= Expect(ItCloseApplicationDiscard(&process,main),
               L"filename application closes cleanly");
  ItRemoveTree(folder);
  return ok;
}

int wmain(void)
{
  WCHAR application[MAX_PATH];

  if (!ItFindApplicationPath(application,_countof(application))) {
    wprintf(L"SKIP: application not built (set NP2_TEST_EXE to override)\n");
    return IT_EXIT_SKIP;
  }

  RunDateScenario();
  RunFilenameScenario();
  return ItFinish();
}
