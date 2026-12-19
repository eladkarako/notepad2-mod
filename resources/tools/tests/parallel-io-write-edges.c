// uses: ParallelIO.c, Worker.c, PathHelper.c
//
// Writer edge cases: invalid handles, empty output and prefix-only output,
// BOM toggles, lossy codepage refusal with a NULL flag, and NULL error/output
// pointers.

#include "unit_test.h"
#include "ParallelIO.h"

static BOOL WriteBytes(const WCHAR *path,const void *data,DWORD size)
{
  return UnitWriteFile(path,data,size);
}

static HANDLE OpenExisting(const WCHAR *path)
{
  return CreateFileW(path,GENERIC_READ | GENERIC_WRITE,0,NULL,
                     OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
}

int wmain(void)
{
  WCHAR root[MAX_PATH_LONG];
  WCHAR file[MAX_PATH_LONG];
  HANDLE handle = INVALID_HANDLE_VALUE;
  DWORD error = 0;
  BOOL dataLoss = TRUE;
  static const BYTE prefix[3] = { 'P', ':', ' ' };
  static const char sentinel[] = "KEEP THIS";
  static const char lossy[] = "AB\xE4\xB8\xAD" "C";

  if (!UnitCreateTempDir(root,_countof(root),L"piowrite"))
    return 1;
  swprintf_s(file,_countof(file),L"%ls\\out.bin",root);

  error = 0;
  Check(!PIO_WriteRaw(INVALID_HANDLE_VALUE,"abc",3,NULL,0,&error) &&
        error != 0,L"raw write to an invalid handle fails with an error");
  error = 0;
  Check(!PIO_WriteUtf16(INVALID_HANDLE_VALUE,"abc",3,FALSE,TRUE,&error) &&
        error != 0,L"UTF-16 write to an invalid handle fails with an error");
  dataLoss = TRUE;
  error = 0;
  Check(!PIO_WriteCodepage(INVALID_HANDLE_VALUE,"abc",3,1252,FALSE,
          &dataLoss,&error) &&
        error != 0 && !dataLoss,
        L"codepage write to an invalid handle resets data-loss flag");

  Check(WriteBytes(file,"old longer content",18),L"sentinel file written");
  handle = OpenExisting(file);
  error = 0;
  Check(handle != INVALID_HANDLE_VALUE &&
        PIO_WriteRaw(handle,"",0,prefix,sizeof(prefix),&error) &&
        error == 0,L"prefix-only raw write succeeds and truncates");
  CloseHandle(handle);
  Check(UnitFileEquals(file,prefix,sizeof(prefix)),
        L"prefix-only raw output contains the prefix");

  handle = OpenExisting(file);
  Check(handle != INVALID_HANDLE_VALUE &&
        PIO_WriteRaw(handle,"data",4,NULL,0,NULL),
        L"raw write with data and no prefix accepts a NULL error pointer");
  if (handle != INVALID_HANDLE_VALUE)
    CloseHandle(handle);
  Check(UnitFileEquals(file,"data",4),L"raw data was written exactly");

  handle = OpenExisting(file);
  Check(handle != INVALID_HANDLE_VALUE &&
        PIO_WriteUtf16(handle,"",0,FALSE,TRUE,NULL),
        L"empty UTF-16 BOM write accepts a NULL error pointer");
  if (handle != INVALID_HANDLE_VALUE)
    CloseHandle(handle);
  {
    static const BYTE bom[2] = { 0xFF, 0xFE };
    Check(UnitFileEquals(file,bom,2),L"UTF-16 BOM-only output is two bytes");
  }

  handle = OpenExisting(file);
  Check(handle != INVALID_HANDLE_VALUE &&
        PIO_WriteUtf16(handle,"",0,FALSE,FALSE,NULL),
        L"empty UTF-16 write without BOM succeeds");
  if (handle != INVALID_HANDLE_VALUE)
    CloseHandle(handle);
  Check(UnitFileEquals(file,"",0),L"UTF-16 write without BOM empties the file");

  Check(WriteBytes(file,sentinel,sizeof(sentinel) - 1),
        L"sentinel rewritten for lossy test");
  handle = OpenExisting(file);
  Check(handle != INVALID_HANDLE_VALUE &&
        !PIO_WriteCodepage(handle,lossy,sizeof(lossy) - 1,1252,FALSE,
           NULL,&error),
        L"lossy codepage write refuses with a NULL data-loss pointer");
  if (handle != INVALID_HANDLE_VALUE)
    CloseHandle(handle);
  Check(UnitFileEquals(file,sentinel,sizeof(sentinel) - 1),
        L"refused lossy write leaves the file unchanged");

  handle = OpenExisting(file);
  error = 0;
  Check(handle != INVALID_HANDLE_VALUE &&
        PIO_WriteCodepage(handle,lossy,sizeof(lossy) - 1,1252,TRUE,
           NULL,&error) &&
        error == 0,
        L"allowed lossy write accepts a NULL data-loss pointer");
  if (handle != INVALID_HANDLE_VALUE)
    CloseHandle(handle);
  Check(UnitFileEquals(file,"AB?C",4),
        L"lossy write substitutes the replacement character");

  dataLoss = TRUE;
  error = 0;
  handle = OpenExisting(file);
  Check(handle != INVALID_HANDLE_VALUE &&
        PIO_WriteCodepage(handle,"",0,1252,FALSE,&dataLoss,&error) &&
        !dataLoss && error == 0,
        L"empty codepage write succeeds and reports no data loss");
  if (handle != INVALID_HANDLE_VALUE)
    CloseHandle(handle);
  Check(UnitFileEquals(file,"",0),
        L"empty codepage write truncates the file");

  UnitRemoveTree(root);
  return UnitFinish();
}
