// uses: Error.c
//
// Error description boundary cases: exact buffer capacities around the
// trailing full stop, non-ASCII final characters, already punctuated frames,
// repeated captures, format truncation and frame storage limits.

#include "unit_test.h"
#include "Error.h"

int wmain(void)
{
  WCHAR buffer[1024];
  WCHAR frame[512];
  WCHAR *longArgument;
  int i;

  Err_Clear();
  Err_Context(L"abc");
  Check(Err_Describe(buffer,5) && wcscmp(buffer,L"abc.") == 0,
        L"capacity equal to text plus stop appends the stop");
  Check(Err_Describe(buffer,4) && wcscmp(buffer,L"abc") == 0,
        L"capacity equal to text plus terminator skips the stop");
  Check(Err_Describe(buffer,3) && wcscmp(buffer,L"ab") == 0,
        L"shorter capacity truncates text and skips the stop");

  Err_Clear();
  Err_Context(L"Already.");
  Check(Err_Describe(buffer,_countof(buffer)) &&
        wcscmp(buffer,L"Already.") == 0,
        L"an existing full stop is not doubled");
  Err_Clear();
  Err_Context(L"Question?");
  Check(Err_Describe(buffer,_countof(buffer)) &&
        wcscmp(buffer,L"Question?") == 0,
        L"a question mark is not followed by a stop");
  Err_Clear();
  Err_Context(L"closing)");
  Check(Err_Describe(buffer,_countof(buffer)) &&
        wcscmp(buffer,L"closing)") == 0,
        L"a closing parenthesis suppresses the stop");
  Err_Clear();
  Err_Context(L"caf\u00E9");
  Check(Err_Describe(buffer,_countof(buffer)) &&
        wcscmp(buffer,L"caf\u00E9.") == 0,
        L"non-ASCII final characters get a stop");

  // Exactly 255 characters fit in one stored context frame.
  for (i = 0; i < 255; i++)
    frame[i] = L'a' + (WCHAR)(i % 26);
  frame[255] = L'\0';
  Err_Clear();
  Err_Context(frame);
  Check(Err_Describe(buffer,_countof(buffer)) &&
        wcslen(buffer) == 256 && buffer[255] == L'.' &&
        wcsncmp(buffer,frame,255) == 0,
        L"255-character frame is kept whole and gets a stop");

  frame[255] = L'x';
  frame[256] = L'\0';
  Err_Clear();
  Err_Context(frame);
  Check(Err_Describe(buffer,_countof(buffer)) &&
        wcslen(buffer) == 256 && buffer[254] == frame[254] &&
        buffer[255] == L'.',
        L"256-character frame is truncated to 255 plus stop");

  // A repeated capture replaces the code without adding another frame.
  Err_Clear();
  Err_Context(L"Outer");
  Err_Capture(ERROR_FILE_NOT_FOUND);
  Err_Capture(ERROR_ACCESS_DENIED);
  Check(Err_GetCode() == ERROR_ACCESS_DENIED,
        L"second capture overwrites the stored code");
  Err_Describe(buffer,_countof(buffer));
  Check(wcsstr(buffer,L"Outer\n") == buffer &&
        wcsstr(buffer,L"Access is denied") != NULL &&
        wcsstr(buffer,L"cannot find") == NULL,
        L"description shows one frame and the latest cause");

  // Context added after capture still precedes the cause.
  Err_Clear();
  Err_Capture(ERROR_ACCESS_DENIED);
  Err_Context(L"Later context");
  Err_Describe(buffer,_countof(buffer));
  Check(wcsstr(buffer,L"Later context\n") == buffer,
        L"context after capture is still listed before the cause");

  // Format truncation: a long %ls argument fills the frame buffer.
  longArgument = (WCHAR *)malloc(400 * sizeof(WCHAR));
  if (longArgument == NULL)
    return 1;
  for (i = 0; i < 399; i++)
    longArgument[i] = L'z';
  longArgument[399] = L'\0';

  Err_Clear();
  Err_ContextFormat(L"%ls",longArgument);
  Check(Err_Describe(buffer,_countof(buffer)) &&
        wcslen(buffer) == 256 &&
        wcsncmp(buffer,longArgument,255) == 0,
        L"formatted context is truncated to a valid 255 characters");
  free(longArgument);

  // A tiny describe buffer cannot hold even the stop; newline insertion also
  // stops when there is no room.
  Err_Clear();
  Err_Context(L"First frame that is long");
  Err_Context(L"Second");
  Check(Err_Describe(buffer,8) && wcslen(buffer) == 7,
        L"multi-frame description is truncated to capacity");
  Check(wcsncmp(buffer,L"First f",7) == 0,
        L"truncation keeps the first frame prefix");

  Err_Clear();
  return UnitFinish();
}
