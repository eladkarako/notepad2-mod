// uses: PathHelper.c
//
// PathRenameExtensionLong replaces only the extension after the last directory
// separator, adds a missing one and handles empty extensions and overflow.

#include "unit_test.h"
#include "PathHelper.h"

int wmain(void)
{
  WCHAR buffer[MAX_PATH_LONG];
  WCHAR tiny[12];

  wcscpy_s(buffer,_countof(buffer),L"C:\\dir.with.dots\\file");
  Check(PathRenameExtensionLong(buffer,_countof(buffer),L".txt") &&
        wcscmp(buffer,L"C:\\dir.with.dots\\file.txt") == 0,
        L"dot in directory name is not treated as the extension");

  wcscpy_s(buffer,_countof(buffer),L"C:\\a\\file.tar.gz");
  Check(PathRenameExtensionLong(buffer,_countof(buffer),L".ini") &&
        wcscmp(buffer,L"C:\\a\\file.tar.ini") == 0,
        L"only the last extension is replaced");

  wcscpy_s(buffer,_countof(buffer),L"C:/a\\file.txt");
  Check(PathRenameExtensionLong(buffer,_countof(buffer),L".log") &&
        wcscmp(buffer,L"C:/a\\file.log") == 0,
        L"forward slash and backslash both delimit the path");

  wcscpy_s(buffer,_countof(buffer),L"C:\\a\\file.txt");
  Check(PathRenameExtensionLong(buffer,_countof(buffer),L"") &&
        wcscmp(buffer,L"C:\\a\\file") == 0,
        L"empty extension removes the existing extension");

  wcscpy_s(buffer,_countof(buffer),L"C:\\a\\file.txt");
  Check(!PathRenameExtensionLong(buffer,10,L".longextension"),
        L"overflow reports failure");
  Check(wcscmp(buffer,L"C:\\a\\file") == 0,
        L"overflow leaves the path without the old extension");

  wcscpy_s(buffer,_countof(buffer),L"\\\\?\\C:\\very\\long\\path");
  while (wcslen(buffer) < 300)
    wcscat_s(buffer,_countof(buffer),L"\\abcdefghij");
  wcscat_s(buffer,_countof(buffer),L"\\name.old");
  Check(PathRenameExtensionLong(buffer,_countof(buffer),L".new") &&
        wcslen(buffer) > MAX_PATH &&
        wcscmp(buffer + wcslen(buffer) - 9,L"\\name.new") == 0,
        L"rename extension works beyond MAX_PATH");

  Check(!PathRenameExtensionLong(NULL,_countof(buffer),L".x"),
        L"null path fails");
  Check(!PathRenameExtensionLong(tiny,_countof(tiny),NULL),
        L"null extension fails");
  Check(!PathRenameExtensionLong(tiny,0,L".x"),
        L"zero capacity fails");

  return UnitFinish();
}
