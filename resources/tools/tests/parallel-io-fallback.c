// uses: ParallelIO.c, Worker.c, PathHelper.c
//
// Writer behavior when mapping is unavailable or the handle is not writable:
// write-only handles use the fallback path, read-only handles fail with an
// error and leave the file untouched.

#include "unit_test.h"
#include "ParallelIO.h"

static HANDLE OpenTestFile(const WCHAR *path,DWORD access)
{
  return CreateFileW(path,access,FILE_SHARE_READ | FILE_SHARE_WRITE,NULL,
                     OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
}

int wmain(void)
{
  WCHAR root[MAX_PATH_LONG];
  WCHAR file[MAX_PATH_LONG];
  HANDLE handle;
  DWORD error = 0;
  BOOL dataLoss = TRUE;
  static const BYTE prefix[3] = { 'P', ':', ' ' };
  static const char sentinel[] = "UNCHANGED CONTENT";

  if (!UnitCreateTempDir(root,_countof(root),L"piofallback"))
    return 1;
  swprintf_s(file,_countof(file),L"%ls\\out.bin",root);

  Check(UnitWriteFile(file,sentinel,sizeof(sentinel) - 1),
        L"file prepared with longer content");
  handle = OpenTestFile(file,GENERIC_WRITE);
  error = 0;
  Check(handle != INVALID_HANDLE_VALUE &&
        PIO_WriteRaw(handle,"hello world",11,prefix,sizeof(prefix),&error) &&
        error == 0,
        L"write-only raw fallback succeeds with prefix");
  if (handle != INVALID_HANDLE_VALUE)
    CloseHandle(handle);
  Check(UnitFileEquals(file,"P: hello world",14),
        L"raw fallback writes prefix and data and truncates old bytes");

  handle = OpenTestFile(file,GENERIC_WRITE);
  error = 0;
  Check(handle != INVALID_HANDLE_VALUE &&
        PIO_WriteUtf16(handle,"A\xC3\xA9",3,FALSE,TRUE,&error) &&
        error == 0,
        L"write-only UTF-16 fallback succeeds");
  if (handle != INVALID_HANDLE_VALUE)
    CloseHandle(handle);
  {
    static const BYTE expectedLE[] = { 0xFF, 0xFE, 0x41, 0x00, 0xE9, 0x00 };
    Check(UnitFileEquals(file,expectedLE,sizeof(expectedLE)),
          L"UTF-16 fallback writes LE units with BOM");
  }

  handle = OpenTestFile(file,GENERIC_WRITE);
  error = 0;
  Check(handle != INVALID_HANDLE_VALUE &&
        PIO_WriteUtf16(handle,"A\xC3\xA9",3,TRUE,FALSE,&error) &&
        error == 0,
        L"write-only big-endian UTF-16 without BOM succeeds");
  if (handle != INVALID_HANDLE_VALUE)
    CloseHandle(handle);
  {
    static const BYTE expectedBE[] = { 0x00, 0x41, 0x00, 0xE9 };
    Check(UnitFileEquals(file,expectedBE,sizeof(expectedBE)),
          L"big-endian fallback swaps units and omits the BOM");
  }

  handle = OpenTestFile(file,GENERIC_WRITE);
  error = 0;
  dataLoss = TRUE;
  Check(handle != INVALID_HANDLE_VALUE &&
        PIO_WriteCodepage(handle,"A\xC3\xA9",3,1252,FALSE,
          &dataLoss,&error) &&
        !dataLoss && error == 0,
        L"write-only codepage fallback succeeds");
  if (handle != INVALID_HANDLE_VALUE)
    CloseHandle(handle);
  Check(UnitFileEquals(file,"A\xE9",2),
        L"codepage fallback writes the CP1252 bytes");

  handle = OpenTestFile(file,GENERIC_WRITE);
  error = 0;
  Check(handle != INVALID_HANDLE_VALUE &&
        PIO_WriteRaw(handle,"",0,NULL,0,&error) &&
        error == 0,
        L"write-only handle truncates to an empty file");
  if (handle != INVALID_HANDLE_VALUE)
    CloseHandle(handle);
  Check(UnitFileEquals(file,"",0),L"fallback empty output has zero bytes");

  Check(UnitWriteFile(file,sentinel,sizeof(sentinel) - 1),
        L"sentinel restored for read-only checks");
  handle = OpenTestFile(file,GENERIC_READ);
  error = 0;
  Check(handle != INVALID_HANDLE_VALUE &&
        !PIO_WriteRaw(handle,"abc",3,NULL,0,&error) && error != 0,
        L"raw write to a read-only handle fails");
  error = 0;
  Check(handle != INVALID_HANDLE_VALUE &&
        !PIO_WriteUtf16(handle,"abc",3,FALSE,TRUE,&error) && error != 0,
        L"UTF-16 write to a read-only handle fails");
  dataLoss = TRUE;
  error = 0;
  Check(handle != INVALID_HANDLE_VALUE &&
        !PIO_WriteCodepage(handle,"abc",3,1252,FALSE,
          &dataLoss,&error) && error != 0,
        L"codepage write to a read-only handle fails");
  if (handle != INVALID_HANDLE_VALUE)
    CloseHandle(handle);
  Check(UnitFileEquals(file,sentinel,sizeof(sentinel) - 1),
        L"read-only write failures leave the file unchanged");

  UnitRemoveTree(root);
  return UnitFinish();
}
