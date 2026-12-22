// Date-time format integration test.
//
// Covers locale-default insertion, custom picture formats loaded from the
// settings file, the Settings > Date-Time Format dialog with live previews,
// saving custom values through Save Settings Now, and persistence across a
// restart.

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <wchar.h>
#include "integration_test.h"
#include "resource.h"

static void FormatCustomShort(const SYSTEMTIME *st,WCHAR *out,int count)
{
  swprintf_s(out,(size_t)count,L"%04u%02u%02u%02u%02u%02u",
             st->wYear,st->wMonth,st->wDay,st->wHour,st->wMinute,st->wSecond);
}

static void FormatCustomLong(const SYSTEMTIME *st,WCHAR *out,int count)
{
  swprintf_s(out,(size_t)count,L"Week %04u-%02u-%02u %02u:%02u",
             st->wYear,st->wMonth,st->wDay,st->wHour,st->wMinute);
}

static void FormatDefault(BOOL longDate,WCHAR *out,int count)
{
  SYSTEMTIME st;
  WCHAR date[128];
  WCHAR time[128];

  GetLocalTime(&st);
  GetDateFormatW(LOCALE_USER_DEFAULT,longDate ? DATE_LONGDATE : DATE_SHORTDATE,
                 &st,NULL,date,_countof(date));
  GetTimeFormatW(LOCALE_USER_DEFAULT,TIME_NOSECONDS,&st,NULL,
                 time,_countof(time));
  swprintf_s(out,(size_t)count,L"%ls %ls",time,date);
}

// The application converts the formatted value to the document codepage
// (UTF-8 or the ANSI codepage), so apply the same conversion before comparing
// locale-specific names on an untitled ANSI document.
static void FormatDefaultForEditor(HWND editor,BOOL longDate,WCHAR *out,int count)
{
  WCHAR text[256];
  char bytes[2048];
  UINT codePage = (ItEditorCodepage(editor) == SC_CP_UTF8) ? CP_UTF8 : CP_ACP;
  int length;

  FormatDefault(longDate,text,_countof(text));
  length = WideCharToMultiByte(codePage,0,text,-1,bytes,_countof(bytes),
                               NULL,NULL);
  if (length <= 0 ||
      MultiByteToWideChar(codePage,0,bytes,length,out,count) <= 0)
    lstrcpynW(out,text,count);
}

static BOOL EditorTextEqualsWide(HWND editor,const WCHAR *expected)
{
  WCHAR buffer[2048];

  buffer[0] = L'\0';
  SendMessageW(editor,WM_GETTEXT,_countof(buffer),(LPARAM)buffer);
  return wcscmp(buffer,expected) == 0;
}

static BOOL WaitForEditorTextWideOneOf(HWND editor,const WCHAR *first,
                                       const WCHAR *second)
{
  DWORD waited = 0;

  for (;;) {
    if (EditorTextEqualsWide(editor,first) ||
        (second != NULL && EditorTextEqualsWide(editor,second)))
      return TRUE;
    if (waited >= IT_TIMEOUT_MS)
      return FALSE;
    Sleep(50);
    waited += 50;
  }
}

static void ClearEditor(HWND editor)
{
  SendMessageW(editor,SCI_CLEARALL,0,0);
}

static BOOL OpenDateTimeDialog(HWND main,DWORD pid,HWND *dialog)
{
  if (!ItPostCommand(main,IDM_VIEW_DATETIMEFORMAT))
    return FALSE;
  if (!ItWaitForDialog(pid,dialog))
    return FALSE;
  return ItWaitForDialogText(*dialog,L"Date-Time Format");
}

static BOOL WaitForDialogItemText(HWND dialog,int control,const WCHAR *expected)
{
  DWORD waited = 0;
  WCHAR buffer[1024];

  for (;;) {
    buffer[0] = L'\0';
    ItGetDialogItemText(dialog,control,buffer,_countof(buffer));
    if (wcscmp(buffer,expected) == 0)
      return TRUE;
    if (waited >= IT_TIMEOUT_MS)
      return FALSE;
    Sleep(50);
    waited += 50;
  }
}

static BOOL WaitForDialogItemContains(HWND dialog,int control,
                                      const WCHAR *needle)
{
  DWORD waited = 0;
  WCHAR buffer[1024];

  for (;;) {
    buffer[0] = L'\0';
    ItGetDialogItemText(dialog,control,buffer,_countof(buffer));
    if (wcsstr(buffer,needle) != NULL)
      return TRUE;
    if (waited >= IT_TIMEOUT_MS)
      return FALSE;
    Sleep(50);
    waited += 50;
  }
}

static BOOL TestCustomFormat(void)
{
  WCHAR folder[MAX_PATH];
  WCHAR executable[MAX_PATH_LONG];
  WCHAR iniFile[MAX_PATH_LONG];
  PROCESS_INFORMATION process;
  HWND main = NULL;
  HWND editor = NULL;
  HWND dialog = NULL;
  SYSTEMTIME before;
  SYSTEMTIME after;
  WCHAR expectedBefore[256];
  WCHAR expectedAfter[256];
  WCHAR preview[1024];
  WCHAR value[256];
  BOOL ok = TRUE;

  if (!ItCreateTestApplication(folder,_countof(folder),
        executable,_countof(executable),L"datetime-custom",
        "[notepad2]\r\n[Settings]\r\nSaveSettings=0\r\n"
        "[Settings2]\r\n"
        "DateTimeShort=yyyyMMddHHmmss\r\n"
        "DateTimeLong='Week' yyyy-MM-dd HH:mm\r\n")) {
    wprintf(L"FAIL: could not prepare the custom test application\n");
    return FALSE;
  }
  swprintf_s(iniFile,_countof(iniFile),L"%ls\\notepad2.ini",folder);

  if (!ItStartTestApplication(folder,executable,L"-n",&process,&main,&editor)) {
    wprintf(L"FAIL: custom application did not start\n");
    ItRemoveTree(folder);
    return FALSE;
  }

  GetLocalTime(&before);
  FormatCustomShort(&before,expectedBefore,_countof(expectedBefore));
  ok &= Expect(ItPostCommand(main,IDM_EDIT_INSERT_SHORTDATE),
               L"Insert Short Date command is posted");
  GetLocalTime(&after);
  FormatCustomShort(&after,expectedAfter,_countof(expectedAfter));
  ok &= Expect(WaitForEditorTextWideOneOf(editor,expectedBefore,expectedAfter),
               L"custom short format is inserted from the settings file");

  ClearEditor(editor);
  GetLocalTime(&before);
  FormatCustomLong(&before,expectedBefore,_countof(expectedBefore));
  ok &= Expect(ItPostCommand(main,IDM_EDIT_INSERT_LONGDATE),
               L"Insert Long Date command is posted");
  GetLocalTime(&after);
  FormatCustomLong(&after,expectedAfter,_countof(expectedAfter));
  ok &= Expect(WaitForEditorTextWideOneOf(editor,expectedBefore,expectedAfter),
               L"custom long format is inserted from the settings file");

  ok &= Expect(OpenDateTimeDialog(main,process.dwProcessId,&dialog),
               L"Date-Time Format dialog opens");
  ItGetDialogItemText(dialog,100,value,_countof(value));
  ok &= Expect(wcscmp(value,L"yyyyMMddHHmmss") == 0,
               L"short format field shows the saved custom format");
  ItGetDialogItemText(dialog,102,value,_countof(value));
  ok &= Expect(wcscmp(value,L"'Week' yyyy-MM-dd HH:mm") == 0,
               L"long format field shows the saved custom format");
  ok &= Expect(WaitForDialogItemContains(dialog,101,L"Preview: ") &&
               !ItDialogContainsText(dialog,L"(invalid format)"),
               L"short preview shows a formatted value");
  ok &= Expect(WaitForDialogItemContains(dialog,103,L"Preview: ") &&
               !ItDialogContainsText(dialog,L"(invalid format)"),
               L"long preview shows a formatted value");

  ok &= Expect(ItSetDialogItemText(dialog,100,L"yyyy"),
               L"short format field accepts new text");
  GetLocalTime(&before);
  swprintf_s(value,_countof(value),L"Preview: %04u",before.wYear);
  ok &= Expect(WaitForDialogItemText(dialog,101,value),
               L"short preview updates live while typing");

  ok &= Expect(ItSetDialogItemText(dialog,102,L"'L' yyyy"),
               L"long format field accepts new text");
  swprintf_s(value,_countof(value),L"Preview: L %04u",before.wYear);
  ok &= Expect(WaitForDialogItemText(dialog,103,value),
               L"long preview updates live while typing");

  ok &= Expect(ItCloseDialog(dialog,IDOK),L"dialog accepts the new formats");

  GetLocalTime(&before);
  swprintf_s(expectedBefore,_countof(expectedBefore),L"%04u",before.wYear);
  ClearEditor(editor);
  ok &= Expect(ItPostCommand(main,IDM_EDIT_INSERT_SHORTDATE),
               L"short insertion uses the dialog value immediately");
  ok &= Expect(WaitForEditorTextWideOneOf(editor,expectedBefore,NULL),
               L"short insertion matches the edited format");

  ClearEditor(editor);
  swprintf_s(expectedBefore,_countof(expectedBefore),L"L %04u",before.wYear);
  ok &= Expect(ItPostCommand(main,IDM_EDIT_INSERT_LONGDATE),
               L"long insertion uses the dialog value immediately");
  ok &= Expect(WaitForEditorTextWideOneOf(editor,expectedBefore,NULL),
               L"long insertion matches the edited format");

  ok &= Expect(ItPostCommand(main,IDM_VIEW_SAVESETTINGSNOW),
               L"Save Settings Now command is posted");
  ok &= Expect(ItWaitForDialog(process.dwProcessId,&dialog) &&
               ItWaitForDialogText(dialog,
                 L"The current program settings have been saved."),
               L"Save Settings Now reports success");
  ok &= Expect(ItCloseDialog(dialog,IDOK),L"save confirmation closes");

  value[0] = L'\0';
  GetPrivateProfileStringW(L"Settings2",L"DateTimeShort",L"",value,
                           _countof(value),iniFile);
  ok &= Expect(wcscmp(value,L"yyyy") == 0,
               L"custom short format is saved to the settings file");
  value[0] = L'\0';
  GetPrivateProfileStringW(L"Settings2",L"DateTimeLong",L"",value,
                           _countof(value),iniFile);
  ok &= Expect(wcscmp(value,L"'L' yyyy") == 0,
               L"custom long format is saved to the settings file");

  ok &= Expect(ItCloseApplicationDiscard(&process,main),
               L"custom application closes cleanly");

  if (!ItStartTestApplication(folder,executable,L"-n",&process,&main,&editor)) {
    wprintf(L"FAIL: custom application did not restart\n");
    ItRemoveTree(folder);
    return FALSE;
  }
  GetLocalTime(&before);
  swprintf_s(expectedBefore,_countof(expectedBefore),L"%04u",before.wYear);
  ok &= Expect(ItPostCommand(main,IDM_EDIT_INSERT_SHORTDATE),
               L"short insertion is posted after restart");
  ok &= Expect(WaitForEditorTextWideOneOf(editor,expectedBefore,NULL),
               L"saved short format survives a restart");
  ClearEditor(editor);
  GetLocalTime(&before);
  swprintf_s(expectedBefore,_countof(expectedBefore),L"L %04u",before.wYear);
  ok &= Expect(ItPostCommand(main,IDM_EDIT_INSERT_LONGDATE),
               L"long insertion is posted after restart");
  ok &= Expect(WaitForEditorTextWideOneOf(editor,expectedBefore,NULL),
               L"saved long format survives a restart");

  ok &= Expect(OpenDateTimeDialog(main,process.dwProcessId,&dialog),
               L"dialog reopens after restart");
  ItGetDialogItemText(dialog,100,value,_countof(value));
  ok &= Expect(wcscmp(value,L"yyyy") == 0,
               L"dialog shows the persisted short format");
  ItGetDialogItemText(dialog,102,preview,_countof(preview));
  ok &= Expect(wcscmp(preview,L"'L' yyyy") == 0,
               L"dialog shows the persisted long format");
  ok &= Expect(ItCloseDialog(dialog,IDCANCEL),L"dialog cancels cleanly");
  ok &= Expect(ItCloseApplicationDiscard(&process,main),
               L"restarted application closes cleanly");
  ItRemoveTree(folder);
  return ok;
}

static BOOL TestDefaultFormat(void)
{
  WCHAR folder[MAX_PATH];
  WCHAR executable[MAX_PATH_LONG];
  PROCESS_INFORMATION process;
  HWND main = NULL;
  HWND editor = NULL;
  HWND dialog = NULL;
  SYSTEMTIME before;
  SYSTEMTIME after;
  WCHAR expectedBefore[256];
  WCHAR expectedAfter[256];
  WCHAR value[256];
  BOOL ok = TRUE;

  if (!ItCreateTestApplication(folder,_countof(folder),
        executable,_countof(executable),L"datetime-default",
        "[notepad2]\r\n[Settings]\r\nSaveSettings=0\r\n")) {
    wprintf(L"FAIL: could not prepare the default test application\n");
    return FALSE;
  }

  if (!ItStartTestApplication(folder,executable,L"-n",&process,&main,&editor)) {
    wprintf(L"FAIL: default application did not start\n");
    ItRemoveTree(folder);
    return FALSE;
  }

  GetLocalTime(&before);
  FormatDefaultForEditor(editor,FALSE,expectedBefore,_countof(expectedBefore));
  ok &= Expect(ItPostCommand(main,IDM_EDIT_INSERT_SHORTDATE),
               L"default short insertion is posted");
  GetLocalTime(&after);
  FormatDefaultForEditor(editor,FALSE,expectedAfter,_countof(expectedAfter));
  ok &= Expect(WaitForEditorTextWideOneOf(editor,expectedBefore,expectedAfter),
               L"empty short format uses locale time and short date");

  ClearEditor(editor);
  GetLocalTime(&before);
  FormatDefaultForEditor(editor,TRUE,expectedBefore,_countof(expectedBefore));
  ok &= Expect(ItPostCommand(main,IDM_EDIT_INSERT_LONGDATE),
               L"default long insertion is posted");
  GetLocalTime(&after);
  FormatDefaultForEditor(editor,TRUE,expectedAfter,_countof(expectedAfter));
  ok &= Expect(WaitForEditorTextWideOneOf(editor,expectedBefore,expectedAfter),
               L"empty long format uses locale time and long date");

  ok &= Expect(OpenDateTimeDialog(main,process.dwProcessId,&dialog),
               L"default Date-Time Format dialog opens");
  ItGetDialogItemText(dialog,100,value,_countof(value));
  ok &= Expect(value[0] != L'\0',
               L"empty short format is shown as its default picture");
  ItGetDialogItemText(dialog,102,value,_countof(value));
  ok &= Expect(value[0] != L'\0',
               L"empty long format is shown as its default picture");
  ok &= Expect(WaitForDialogItemContains(dialog,101,L"Preview: "),
               L"short preview is populated for the default format");
  ok &= Expect(WaitForDialogItemContains(dialog,103,L"Preview: "),
               L"long preview is populated for the default format");
  ok &= Expect(ItCloseDialog(dialog,IDCANCEL),L"default dialog cancels cleanly");
  ok &= Expect(ItCloseApplicationDiscard(&process,main),
               L"default application closes cleanly");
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

  ok &= TestCustomFormat();
  ok &= TestDefaultFormat();
  (void)ok;
  return ItFinish();
}
