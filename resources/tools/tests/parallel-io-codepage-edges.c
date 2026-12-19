// uses: ParallelIO.c, Worker.c, PathHelper.c
//
// Codepage read conversion edge cases: reference comparisons for single-byte,
// double-byte and UTF-8 input, stateful UTF-7, ACP aliases, zero padding and
// discarded outputs.

#include "unit_test.h"
#include "ParallelIO.h"

static char *ReferenceToUtf8(UINT codePage,const char *data,SIZE_T size,
                             SIZE_T *outputSize)
{
  int wideLength;
  int utf8Length;
  WCHAR *wide;
  char *utf8;

  *outputSize = 0;
  if (size > (SIZE_T)INT_MAX)
    return NULL;
  wideLength = MultiByteToWideChar(codePage,0,data,(int)size,NULL,0);
  if (wideLength <= 0)
    return NULL;
  wide = (WCHAR *)HeapAlloc(GetProcessHeap(),0,
                              (size_t)wideLength * sizeof(WCHAR));
  if (wide == NULL)
    return NULL;
  if (MultiByteToWideChar(codePage,0,data,(int)size,wide,wideLength) != wideLength) {
    HeapFree(GetProcessHeap(),0,wide);
    return NULL;
  }
  utf8Length = WideCharToMultiByte(CP_UTF8,0,wide,wideLength,NULL,0,NULL,NULL);
  if (utf8Length <= 0) {
    HeapFree(GetProcessHeap(),0,wide);
    return NULL;
  }
  utf8 = (char *)HeapAlloc(GetProcessHeap(),0,(size_t)utf8Length);
  if (utf8 == NULL) {
    HeapFree(GetProcessHeap(),0,wide);
    return NULL;
  }
  if (WideCharToMultiByte(CP_UTF8,0,wide,wideLength,utf8,utf8Length,
        NULL,NULL) != utf8Length) {
    HeapFree(GetProcessHeap(),0,utf8);
    HeapFree(GetProcessHeap(),0,wide);
    return NULL;
  }
  HeapFree(GetProcessHeap(),0,wide);
  *outputSize = (SIZE_T)utf8Length;
  return utf8;
}

static BOOL MatchesReference(UINT codePage,const char *data,SIZE_T size)
{
  size_t referenceSize = 0;
  char *reference = ReferenceToUtf8(codePage,data,size,&referenceSize);
  char *actual = NULL;
  DWORD actualSize = 0;
  DWORD error = 0;
  BOOL ok;
  size_t i;

  ok = reference != NULL &&
       PIO_CodepageToUtf8(data,size,codePage,&actual,&actualSize,&error) &&
       error == 0 && actual != NULL && actualSize == (DWORD)referenceSize &&
       memcmp(actual,reference,referenceSize) == 0;
  if (ok) {
    for (i = actualSize; i < actualSize + 16; i++) {
      if (actual[i] != '\0')
        ok = FALSE;
    }
  }
  if (actual != NULL)
    GlobalFree(actual);
  if (reference != NULL)
    HeapFree(GetProcessHeap(),0,reference);
  return ok;
}

int wmain(void)
{
  static const char cp1251[] = "\xCF\xF0\xE8\xE2\xE5\xF2";
  static const char cp1252[] = "A\xE9\x80" "B";
  static const char cp932[] = "\x82\xA0\x83\x41\x82\xA2";
  static const char utf8[] = "A\xC3\xA9\xE4\xB8\xAD\xF0\x9F\x98\x80";
  static const char utf7Text[] = "Hello \xC3\xA9 world";
  char *output = NULL;
  DWORD outputSize = 0;
  DWORD error = 0;
  BOOL ok;

  Check(MatchesReference(1251,cp1251,sizeof(cp1251) - 1),
        L"CP1251 matches the Win32 conversion");
  Check(MatchesReference(1252,cp1252,sizeof(cp1252) - 1),
        L"CP1252 control and accented bytes match");
  Check(MatchesReference(932,cp932,sizeof(cp932) - 1),
        L"CP932 DBCS input matches the Win32 conversion");
  Check(MatchesReference(CP_UTF8,utf8,sizeof(utf8) - 1),
        L"UTF-8 codepage input passes through unchanged");

  ok = PIO_CodepageToUtf8(cp1252,sizeof(cp1252) - 1,1252,
         &output,&outputSize,&error) &&
       output != NULL && outputSize > 0;
  Check(ok,L"CP1252 parallel conversion succeeds");
  if (ok) {
    DWORD i;
    for (i = outputSize; i < outputSize + 16; i++) {
      if (output[i] != '\0')
        ok = FALSE;
    }
  }
  Check(ok,L"converted output keeps zero padding after the text");
  if (output != NULL)
    GlobalFree(output);

  output = (char *)1;
  outputSize = 0;
  error = 5;
  Check(PIO_CodepageToUtf8("abc",3,1252,NULL,&outputSize,&error) &&
        outputSize == 3 && error == 0,
        L"parallel conversion works without an output pointer");
  Check(PIO_CodepageToUtf8("abc",3,1252,NULL,NULL,NULL),
        L"parallel conversion accepts all NULL output pointers");

  {
    WCHAR wide[32];
    char utf7[64];
    int wideLength = MultiByteToWideChar(CP_UTF8,0,utf7Text,
                        (int)sizeof(utf7Text) - 1,wide,32);
    int utf7Length = WideCharToMultiByte(CP_UTF7,0,wide,wideLength,
                        utf7,64,NULL,NULL);
    output = NULL;
    outputSize = 0;
    error = 0;
    Check(utf7Length > 0 &&
          PIO_CodepageToUtf8(utf7,(SIZE_T)utf7Length,CP_UTF7,
            &output,&outputSize,&error) &&
          output != NULL && outputSize == sizeof(utf7Text) - 1 &&
          memcmp(output,utf7Text,sizeof(utf7Text) - 1) == 0,
          L"stateful UTF-7 input decodes across the serial path");
    if (output != NULL)
      GlobalFree(output);
  }

  Check(MatchesReference(CP_ACP,"A\xE9",2),
        L"CP_ACP input matches the active ANSI code page");

  output = (char *)1;
  outputSize = 99;
  error = 66;
  Check(PIO_CodepageToUtf8("",0,1252,&output,&outputSize,&error) &&
        output == NULL && outputSize == 0 && error == 0,
        L"empty input resets output and error before code page lookup");
  Check(PIO_CodepageToUtf8("",0,12345,&output,&outputSize,&error),
        L"empty input does not validate the code page");

  output = NULL;
  outputSize = 0;
  error = 0;
  Check(!PIO_CodepageToUtf8("abc",3,12345,&output,&outputSize,&error) &&
        output == NULL && outputSize == 0 && error != 0,
        L"invalid code page fails for non-empty input");

  return UnitFinish();
}
