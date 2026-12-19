// uses: Error.c
//
// Error formatting: context frames, printf-style contexts, cause capture,
// punctuation, frame limits and buffer handling.

#include "unit_test.h"
#include "Error.h"

static BOOL Contains(const WCHAR *text,const WCHAR *needle)
{
  return wcsstr(text,needle) != NULL;
}

int wmain(void)
{
  WCHAR buffer[1024];
  WCHAR longText[400];
  int i;

  Err_Clear();
  Check(!Err_Occurred(),L"cleared state has no error");
  Check(Err_GetCode() == 0,L"cleared state has code zero");
  Check(!Err_Describe(buffer,_countof(buffer)) && buffer[0] == L'\0',
        L"describing a cleared state fails with an empty buffer");

  Check(!Err_Describe(NULL,_countof(buffer)),L"NULL describe buffer fails");
  Check(!Err_Describe(buffer,0),L"zero describe capacity fails");

  Err_ContextFormat(L"Opening %ls (%d)",L"file.txt",7);
  Check(Err_Occurred(),L"context marks an error");
  Check(Err_GetCode() == 0,L"context without cause has code zero");
  Check(Err_Describe(buffer,_countof(buffer)) &&
        wcscmp(buffer,L"Opening file.txt (7)") == 0,
        L"formatted context is described verbatim without a trailing stop");

  Err_Clear();
  Err_Context(L"Done!");
  Err_Describe(buffer,_countof(buffer));
  Check(wcscmp(buffer,L"Done!") == 0,L"punctuation is not doubled");

  Err_Clear();
  Err_Context(L"Quoted");
  Err_Describe(buffer,_countof(buffer));
  Check(wcscmp(buffer,L"Quoted.") == 0,L"plain frame gets a full stop");

  Err_Clear();
  Err_Context(L"Ends with \"");
  Err_Describe(buffer,_countof(buffer));
  Check(wcscmp(buffer,L"Ends with \".") == 0,L"trailing quote gets a full stop");

  Err_Clear();
  Err_Context(L"  spaces  ");
  Err_Describe(buffer,_countof(buffer));
  Check(wcscmp(buffer,L"  spaces  ") == 0,
        L"frame text itself is stored unchanged");

  Err_Clear();
  Err_Context(L"First");
  Err_ContextFormat(L"Second %d",2);
  Err_Capture(ERROR_FILE_NOT_FOUND);
  Check(Err_GetCode() == ERROR_FILE_NOT_FOUND,L"explicit cause code is kept");
  Check(Err_Describe(buffer,_countof(buffer)),L"chain with cause is described");
  Check(Contains(buffer,L"First") && Contains(buffer,L"Second 2") &&
        Contains(buffer,L"\n") && Contains(buffer,L"cannot find"),
        L"frames and cause appear in order on separate lines");

  Err_Clear();
  SetLastError(ERROR_ACCESS_DENIED);
  Err_ContextLastError(L"Saving %ls",L"notes.txt");
  Check(Err_GetCode() == ERROR_ACCESS_DENIED,
        L"context-last-error captures the Win32 code");
  Err_Describe(buffer,_countof(buffer));
  Check(Contains(buffer,L"Saving notes.txt") && Contains(buffer,L"Access is denied"),
        L"captured cause is formatted from the system message");

  Err_Clear();
  Err_Capture(0);
  Check(Err_Occurred() && Err_GetCode() == 0,
        L"captured zero code still counts as an error");
  Err_Describe(buffer,_countof(buffer));
  Check(buffer[0] != L'\0',L"zero code still describes a cause");

  Err_Clear();
  Err_Capture(0x12345678);
  Err_Describe(buffer,_countof(buffer));
  Check(Contains(buffer,L"0x12345678") || Contains(buffer,L"12345678"),
        L"unknown Win32 code is reported numerically");

  Err_Clear();
  for (i = 0; i < 10; i++)
    Err_ContextFormat(L"frame%02d",i);
  Err_Describe(buffer,_countof(buffer));
  Check(Contains(buffer,L"frame00") && Contains(buffer,L"frame07") &&
        !Contains(buffer,L"frame08"),
        L"only the first eight context frames are kept");

  for (i = 0; i < 300; i++)
    longText[i] = L'x';
  longText[300] = L'\0';
  Err_Clear();
  Err_Context(longText);
  Err_Describe(buffer,_countof(buffer));
  Check(wcslen(buffer) == NP2_ERROR_CONTEXT_MAX - 1 + 1,
        L"one frame is limited to 255 characters plus punctuation");
  Check(buffer[0] == L'x' && buffer[NP2_ERROR_CONTEXT_MAX - 1] == L'.',
        L"truncated frame keeps its start and final stop");

  Err_Clear();
  Err_Context(L"12345");
  Check(Err_Describe(buffer,5) && wcscmp(buffer,L"1234") == 0,
        L"small buffer truncates without terminator overflow");
  Check(Err_Describe(buffer,2) && wcscmp(buffer,L"1") == 0,
        L"two-character buffer describes one character");
  Check(!Err_Describe(buffer,1) && buffer[0] == L'\0',
        L"one-character buffer cannot hold a description");

  Err_Clear();
  Check(!Err_Occurred(),L"final clear restores the empty state");
  return UnitFinish();
}
