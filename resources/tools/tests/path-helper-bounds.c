// uses: PathHelper.c
//
// Exact capacity boundaries for the path string helpers: append, remove file
// spec, rename extension and extended-path conversion.

#include "unit_test.h"
#include "PathHelper.h"

int wmain(void)
{
  WCHAR buffer[64];
  WCHAR extended[32];

  // PathAppendLong: "C:\dir" + "\" + "file" needs 11 chars plus a terminator.
  wcscpy_s(buffer,_countof(buffer),L"C:\\dir");
  Check(PathAppendLong(buffer,12,L"file") && wcscmp(buffer,L"C:\\dir\\file") == 0,
        L"append fits exactly in the capacity");
  wcscpy_s(buffer,_countof(buffer),L"C:\\dir");
  Check(!PathAppendLong(buffer,11,L"file") &&
        wcscmp(buffer,L"C:\\dir\\fil") == 0,
        L"append one character short fails and truncates");

  wcscpy_s(buffer,_countof(buffer),L"C:\\dir\\");
  Check(PathAppendLong(buffer,12,L"file") && wcscmp(buffer,L"C:\\dir\\file") == 0,
        L"append with a trailing separator does not add another one");

  // PathRemoveFileSpecLong on mixed separators and relative names.
  wcscpy_s(buffer,_countof(buffer),L"C:\\a\\b\\c.txt");
  Check(PathRemoveFileSpecLong(buffer,_countof(buffer)) &&
        wcscmp(buffer,L"C:\\a\\b") == 0,
        L"remove file spec drops the final component");
  wcscpy_s(buffer,_countof(buffer),L"C:\\a\\b\\");
  Check(PathRemoveFileSpecLong(buffer,_countof(buffer)) &&
        wcscmp(buffer,L"C:\\a") == 0,
        L"remove file spec ignores a trailing separator");
  wcscpy_s(buffer,_countof(buffer),L"C:/a/b.txt");
  Check(PathRemoveFileSpecLong(buffer,_countof(buffer)) &&
        wcscmp(buffer,L"C:/a") == 0,
        L"remove file spec honors forward slashes");
  wcscpy_s(buffer,_countof(buffer),L"file.txt");
  Check(PathRemoveFileSpecLong(buffer,_countof(buffer)) &&
        wcscmp(buffer,L"") == 0,
        L"remove file spec on a bare name leaves an empty string");
  wcscpy_s(buffer,_countof(buffer),L"C:\\a");
  Check(PathRemoveFileSpecLong(buffer,_countof(buffer)) &&
        wcscmp(buffer,L"C:") == 0,
        L"remove file spec keeps the drive prefix");

  // PathRenameExtensionLong exact capacity and truncation on failure.
  wcscpy_s(buffer,_countof(buffer),L"a.txt");
  Check(PathRenameExtensionLong(buffer,5,L".md") &&
        wcscmp(buffer,L"a.md") == 0,
        L"extension replacement fits exactly");
  wcscpy_s(buffer,_countof(buffer),L"a.txt");
  Check(!PathRenameExtensionLong(buffer,4,L".md") &&
        wcscmp(buffer,L"a") == 0,
        L"extension replacement one short fails and drops the old extension");

  wcscpy_s(buffer,_countof(buffer),L"readme");
  Check(PathRenameExtensionLong(buffer,11,L".txt") &&
        wcscmp(buffer,L"readme.txt") == 0,
        L"extension is appended to a name without one");
  wcscpy_s(buffer,_countof(buffer),L"C:\\dir.name\\file");
  Check(PathRenameExtensionLong(buffer,21,L".bak") &&
        wcscmp(buffer,L"C:\\dir.name\\file.bak") == 0,
        L"a dot in a directory name is not treated as an extension");
  wcscpy_s(buffer,_countof(buffer),L"a.txt");
  Check(PathRenameExtensionLong(buffer,_countof(buffer),L"") &&
        wcscmp(buffer,L"a") == 0,
        L"an empty extension removes the old extension");
  wcscpy_s(buffer,_countof(buffer),L"a");
  Check(PathRenameExtensionLong(buffer,_countof(buffer),L".c") &&
        wcscmp(buffer,L"a.c") == 0,
        L"an empty extension is appended when there was none");

  // PathToExtendedPath exact capacity, including a UNC path.
  memset(extended,0,sizeof(extended));
  Check(PathToExtendedPath(L"C:\\x",extended,9) &&
        wcscmp(extended,L"\\\\?\\C:\\x") == 0,
        L"extended drive path fits exactly");
  memset(extended,0,sizeof(extended));
  Check(!PathToExtendedPath(L"C:\\x",extended,8) &&
        wcscmp(extended,L"\\\\?\\C:\\") == 0,
        L"extended drive path one short is truncated safely");
  memset(extended,0,sizeof(extended));
  Check(PathToExtendedPath(L"\\\\srv\\share",extended,_countof(extended)) &&
        wcscmp(extended,L"\\\\?\\UNC\\srv\\share") == 0,
        L"UNC path is converted to the UNC extended prefix");
  memset(extended,0,sizeof(extended));
  Check(!PathToExtendedPath(L"\\\\srv\\share",extended,10) &&
        wcscmp(extended,L"\\\\?\\UNC\\s") == 0,
        L"extended UNC path is truncated safely when it does not fit");

  // Already extended input still obeys the capacity.
  memset(extended,0,sizeof(extended));
  Check(!PathToExtendedPath(L"\\\\?\\C:\\long",extended,8) &&
        wcscmp(extended,L"\\\\?\\C:\\") == 0,
        L"already extended path is truncated when the buffer is too small");

  return UnitFinish();
}
