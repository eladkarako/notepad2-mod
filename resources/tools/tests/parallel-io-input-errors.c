// uses: ParallelIO.c, Worker.c, PathHelper.c
//
// Parallel I/O parameter handling: missing and empty files, close behavior,
// NULL output pointers, empty conversions and invalid code pages.

#include "unit_test.h"
#include "ParallelIO.h"

int wmain(void)
{
  WCHAR root[MAX_PATH_LONG];
  WCHAR emptyFile[MAX_PATH_LONG];
  WCHAR dataFile[MAX_PATH_LONG];
  WCHAR missingFile[MAX_PATH_LONG];
  PIOINPUT input;
  DWORD error = 123;
  char *text = NULL;
  DWORD textSize = 0;
  BOOL unicodeError = TRUE;
  static const char sample[] = "sample data";

  if (!UnitCreateTempDir(root,_countof(root),L"pioinput"))
    return 1;
  swprintf_s(emptyFile,_countof(emptyFile),L"%ls\\empty.bin",root);
  swprintf_s(dataFile,_countof(dataFile),L"%ls\\data.bin",root);
  swprintf_s(missingFile,_countof(missingFile),L"%ls\\missing.bin",root);

  Check(UnitWriteFile(emptyFile,"",0),L"empty file created");
  Check(UnitWriteFile(dataFile,sample,sizeof(sample) - 1),L"data file created");

  error = 123;
  Check(!PIOInput_Open(missingFile,&input,&error),
        L"mapping a missing file fails");
  Check(error != 0 && input.hFile == INVALID_HANDLE_VALUE &&
        input.pbData == NULL && input.cbData == 0,
        L"failed open records the error and resets the input");
  Check(!PIOInput_Open(missingFile,&input,NULL),
        L"failed open accepts a NULL error pointer");

  error = 77;
  Check(PIOInput_Open(emptyFile,&input,&error) && error == 0 &&
        input.cbData == 0 && input.hFile != INVALID_HANDLE_VALUE,
        L"empty file opens with zero size");
  error = 99;
  Check(PIOInput_Map(&input,&error) && error == 0 &&
        input.pbData == NULL && !input.bMapped,
        L"empty file maps without a view");
  PIOInput_Close(&input);
  Check(input.hFile == INVALID_HANDLE_VALUE && input.pbData == NULL &&
        input.pbOwned == NULL && input.cbData == 0,
        L"close resets the input structure");
  PIOInput_Close(&input);
  PIOInput_Close(NULL);
  Check(TRUE,L"close is idempotent and NULL-safe");

  error = 0;
  Check(PIOInput_Open(dataFile,&input,&error) &&
        input.cbData == sizeof(sample) - 1,L"data file opens with its size");
  Check(PIOInput_Map(&input,&error) && input.pbData != NULL &&
        (input.bMapped || input.pbOwned != NULL) &&
        memcmp(input.pbData,sample,sizeof(sample) - 1) == 0,
        L"data file contents are accessible after mapping");
  PIOInput_Close(&input);

  Check(PIO_CopyText((const BYTE *)"abc",3,NULL,NULL,NULL),
        L"copy discards output when no pointers are supplied");
  Check(PIO_CopyText((const BYTE *)"abc",3,NULL,&textSize,NULL) &&
        textSize == 0,L"copy without an output pointer reports zero size");
  text = (char *)1;
  textSize = 55;
  error = 42;
  Check(PIO_CopyText(NULL,0,&text,&textSize,&error) &&
        text == NULL && textSize == 0 && error == 0,
        L"empty copy resets outputs and error");

  text = (char *)1;
  textSize = 99;
  error = 42;
  Check(PIO_CodepageToUtf8("",0,1252,&text,&textSize,&error) &&
        text == NULL && textSize == 0 && error == 0,
        L"empty codepage conversion resets outputs");

  text = (char *)1;
  textSize = 99;
  unicodeError = TRUE;
  error = 42;
  Check(PIO_Utf16ToUtf8(NULL,0,FALSE,FALSE,&text,&textSize,
          &unicodeError,&error) &&
        textSize == 0 && !unicodeError && error == 0,
        L"empty UTF-16 conversion clears size, flag and error");
  if (text != NULL)
    GlobalFree(text);

  text = (char *)1;
  textSize = 77;
  error = 12;
  Check(!PIO_CodepageToUtf8("abc",3,12345,&text,&textSize,&error) &&
        text == NULL && textSize == 0 && error != 0,
        L"invalid code page fails and clears the output");
  text = (char *)1;
  textSize = 77;
  error = 12;
  Check(!PIO_ConvertText("abc",3,12345,CP_UTF8,&text,&textSize,&error) &&
        text == NULL && textSize == 0 && error != 0,
        L"invalid source code page in convert fails cleanly");
  text = (char *)1;
  textSize = 77;
  error = 12;
  Check(!PIO_ConvertText("abc",3,CP_UTF8,12345,&text,&textSize,&error) &&
        text == NULL && textSize == 0 && error != 0,
        L"invalid destination code page in convert fails cleanly");

  Check(PIO_CodepageToUtf8("",0,12345,&text,&textSize,&error) &&
        text == NULL && textSize == 0,
        L"empty input succeeds even with an invalid code page");

  UnitRemoveTree(root);
  return UnitFinish();
}
