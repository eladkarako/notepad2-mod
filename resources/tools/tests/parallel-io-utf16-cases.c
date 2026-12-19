// uses: ParallelIO.c, Worker.c, PathHelper.c
//
// UTF-16 read/write edge cases around byte order, BOM handling, odd trailing
// bytes, empty input and discarded output pointers.

#include "unit_test.h"
#include "ParallelIO.h"

int wmain(void)
{
  WCHAR root[MAX_PATH_LONG];
  WCHAR file[MAX_PATH_LONG];
  static const BYTE beNoBom[] = { 0x00, 'A', 0x00, 0xE9 };
  static const BYTE beBom[] = { 0xFE, 0xFF, 0x00, 'A' };
  static const BYTE leBomNoSkip[] = { 0xFF, 0xFE, 'A', 0x00 };
  static const BYTE oddTail[] = { 'A', 0x00, 0xE9 };
  static const char expectedBe[] = "A\xC3\xA9";
  static const char expectedBom[] = "\xEF\xBB\xBF" "A";
  char *text = NULL;
  DWORD textSize = 0;
  BOOL unicodeError = TRUE;
  DWORD error = 77;
  HANDLE handle;

  Check(PIO_Utf16ToUtf8(beNoBom,sizeof(beNoBom),TRUE,FALSE,
          &text,&textSize,&unicodeError,&error) &&
        !unicodeError && text != NULL && textSize == sizeof(expectedBe) - 1 &&
        memcmp(text,expectedBe,sizeof(expectedBe) - 1) == 0,
        L"big-endian data without BOM converts with reverse flag");
  if (text != NULL)
    GlobalFree(text);

  text = NULL;
  Check(PIO_Utf16ToUtf8(beBom,sizeof(beBom),TRUE,TRUE,
          &text,&textSize,&unicodeError,&error) &&
        !unicodeError && text != NULL && textSize == 1 && text[0] == 'A',
        L"big-endian BOM is skipped when requested");
  if (text != NULL)
    GlobalFree(text);

  text = NULL;
  Check(PIO_Utf16ToUtf8(leBomNoSkip,sizeof(leBomNoSkip),FALSE,FALSE,
          &text,&textSize,&unicodeError,&error) &&
        !unicodeError && text != NULL &&
        textSize == sizeof(expectedBom) - 1 &&
        memcmp(text,expectedBom,sizeof(expectedBom) - 1) == 0,
        L"little-endian BOM is encoded as U+FEFF when not skipped");
  if (text != NULL)
    GlobalFree(text);

  text = NULL;
  Check(PIO_Utf16ToUtf8(oddTail,sizeof(oddTail),FALSE,FALSE,
          &text,&textSize,&unicodeError,&error) &&
        !unicodeError && text != NULL && textSize == 3 &&
        memcmp(text,"A\xC3\xA9",3) == 0,
        L"odd non-ASCII trailing byte becomes its UTF-8 byte value");
  if (text != NULL)
    GlobalFree(text);

  text = NULL;
  textSize = 0;
  unicodeError = TRUE;
  error = 55;
  Check(PIO_Utf16ToUtf8(beNoBom,sizeof(beNoBom),TRUE,FALSE,
          NULL,NULL,NULL,NULL),
        L"UTF-16 conversion accepts NULL output and status pointers");
  Check(unicodeError && error == 55 && text == NULL,
        L"NULL status pointers do not touch caller variables");

  text = (char *)1;
  textSize = 99;
  unicodeError = TRUE;
  error = 55;
  Check(PIO_Utf16ToUtf8(NULL,0,FALSE,FALSE,&text,&textSize,
          &unicodeError,&error) &&
        !unicodeError && textSize == 0 && error == 0 &&
        (text == NULL || text[0] == '\0'),
        L"zero-length UTF-16 input yields empty output");
  if (text != NULL)
    GlobalFree(text);

  if (!UnitCreateTempDir(root,_countof(root),L"pioutf16"))
    return 1;
  swprintf_s(file,_countof(file),L"%ls\\out.bin",root);

  handle = CreateFileW(file,GENERIC_READ | GENERIC_WRITE,0,NULL,
              CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
  Check(handle != INVALID_HANDLE_VALUE,L"output file opened");
  error = 0;
  Check(PIO_WriteUtf16(handle,"",0,FALSE,TRUE,&error),
        L"empty UTF-16 write with BOM succeeds");
  CloseHandle(handle);
  {
    static const BYTE bomLE[2] = { 0xFF, 0xFE };
    Check(UnitFileEquals(file,bomLE,sizeof(bomLE)),
          L"empty UTF-16 write with BOM produces the BOM only");
  }

  handle = CreateFileW(file,GENERIC_READ | GENERIC_WRITE,0,NULL,
              OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
  error = 0;
  Check(PIO_WriteUtf16(handle,"",0,FALSE,FALSE,&error),
        L"empty UTF-16 write without BOM succeeds");
  CloseHandle(handle);
  Check(UnitFileEquals(file,"",0),
        L"empty UTF-16 write without BOM truncates to zero bytes");

  handle = CreateFileW(file,GENERIC_READ | GENERIC_WRITE,0,NULL,
              OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
  error = 0;
  Check(PIO_WriteUtf16(handle,"",0,TRUE,TRUE,&error),
        L"empty big-endian UTF-16 write with BOM succeeds");
  CloseHandle(handle);
  {
    static const BYTE bomBE[2] = { 0xFE, 0xFF };
    Check(UnitFileEquals(file,bomBE,sizeof(bomBE)),
          L"empty big-endian write produces the reverse BOM");
  }

  UnitRemoveTree(root);
  return UnitFinish();
}
