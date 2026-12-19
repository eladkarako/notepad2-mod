// uses: ParallelIO.c, Worker.c, PathHelper.c
//
// PIO_ConvertText edge cases: same-code-page copies, ACP aliases, empty input,
// invalid code pages, replacement of unmappable characters and NULL outputs.

#include "unit_test.h"
#include "ParallelIO.h"

int wmain(void)
{
  char *output = NULL;
  DWORD outputSize = 0;
  DWORD error = 77;
  static const char sample[] = "convert me";
  static const char utf8[] = "A\xC3\xA9";
  static const char unicodeText[] = "A\xE4\xB8\xAD";

  Check(PIO_ConvertText(sample,sizeof(sample) - 1,1252,1252,
          &output,&outputSize,&error) &&
        error == 0 && output != NULL &&
        outputSize == sizeof(sample) - 1 &&
        memcmp(output,sample,sizeof(sample) - 1) == 0,
        L"same source and destination copy the text");
  if (output != NULL) {
    BOOL padding = TRUE;
    DWORD i;
    for (i = outputSize; i < outputSize + 16; i++) {
      if (output[i] != '\0')
        padding = FALSE;
    }
    Check(padding,L"copied output keeps zero padding");
    GlobalFree(output);
  }

  output = NULL;
  outputSize = 0;
  error = 0;
  Check(PIO_ConvertText(sample,4,CP_ACP,(UINT)GetACP(),
          &output,&outputSize,&error) &&
        output != NULL && outputSize == 4 &&
        memcmp(output,sample,4) == 0,
        L"CP_ACP alias equal to the active code page copies");
  if (output != NULL)
    GlobalFree(output);

  output = (char *)1;
  outputSize = 55;
  error = 44;
  Check(PIO_ConvertText("",0,CP_UTF8,1252,&output,&outputSize,&error) &&
        output == NULL && outputSize == 0 && error == 0,
        L"empty input between different code pages is empty output");
  Check(PIO_ConvertText("",0,CP_UTF8,CP_UTF8,&output,&outputSize,&error) &&
        output == NULL && outputSize == 0 && error == 0,
        L"empty input with equal code pages is empty output");

  output = (char *)1;
  outputSize = 55;
  error = 44;
  Check(!PIO_ConvertText("abc",3,12345,CP_UTF8,
          &output,&outputSize,&error) &&
        output == NULL && outputSize == 0 && error != 0,
        L"invalid source code page resets the output and fails");
  output = (char *)1;
  outputSize = 55;
  error = 44;
  Check(!PIO_ConvertText("abc",3,CP_UTF8,12345,
          &output,&outputSize,&error) &&
        output == NULL && outputSize == 0 && error != 0,
        L"invalid destination code page resets the output and fails");

  output = NULL;
  outputSize = 0;
  error = 0;
  Check(PIO_ConvertText(utf8,sizeof(utf8) - 1,CP_UTF8,1252,
          &output,&outputSize,&error) &&
        output != NULL && outputSize == 2 &&
        memcmp(output,"A\xE9",2) == 0,
        L"UTF-8 to CP1252 converts accented characters");
  if (output != NULL)
    GlobalFree(output);

  output = NULL;
  outputSize = 0;
  error = 0;
  Check(PIO_ConvertText(unicodeText,sizeof(unicodeText) - 1,CP_UTF8,1252,
          &output,&outputSize,&error) &&
        output != NULL && outputSize == 2 &&
        memcmp(output,"A?",2) == 0,
        L"unmappable characters use the code page replacement");
  if (output != NULL)
    GlobalFree(output);

  output = NULL;
  outputSize = 0;
  error = 0;
  Check(PIO_ConvertText(utf8,sizeof(utf8) - 1,CP_UTF8,1252,
          NULL,&outputSize,&error) &&
        outputSize == 2 && error == 0,
        L"conversion discards output but reports its size");
  output = (char *)1;
  outputSize = 0;
  error = 0;
  Check(PIO_ConvertText(utf8,sizeof(utf8) - 1,CP_UTF8,1252,
          NULL,NULL,NULL),
        L"conversion accepts all NULL output pointers");
  output = (char *)1;
  outputSize = 0;
  error = 0;
  Check(PIO_ConvertText(utf8,sizeof(utf8) - 1,1252,CP_UTF8,
          &output,NULL,NULL) && output != NULL,
        L"conversion accepts a NULL size and error pointer");
  if (output != NULL)
    GlobalFree(output);

  output = NULL;
  outputSize = 0;
  error = 0;
  Check(PIO_ConvertText("\xEF\xBB\xBF" "abc",6,CP_UTF8,CP_UTF8,
          &output,&outputSize,&error) &&
        output != NULL && outputSize == 6 &&
        memcmp(output,"\xEF\xBB\xBF" "abc",6) == 0,
        L"same UTF-8 source and destination preserves a BOM unchanged");
  if (output != NULL)
    GlobalFree(output);

  return UnitFinish();
}
