// uses: PathHelper.c
//
// PathFindFirstFile, PathFileExistsLong, PathIsDirectoryLong and the attribute
// wrappers work on ordinary and wildcard paths.

#include "unit_test.h"
#include "PathHelper.h"

int wmain(void)
{
  WCHAR root[MAX_PATH_LONG];
  WCHAR file[MAX_PATH_LONG];
  WCHAR pattern[MAX_PATH_LONG];
  WCHAR missing[MAX_PATH_LONG];
  WIN32_FIND_DATAW data;
  HANDLE find;
  DWORD attributes;

  if (!UnitCreateTempDir(root,_countof(root),L"findfirst"))
    return 1;
  swprintf_s(file,_countof(file),L"%ls\\sample.txt",root);
  swprintf_s(pattern,_countof(pattern),L"%ls\\*.txt",root);
  swprintf_s(missing,_countof(missing),L"%ls\\absent.txt",root);

  Check(UnitWriteFile(file,"abc",3),L"test file written");
  Check(PathFileExistsLong(root),L"directory exists");
  Check(PathIsDirectoryLong(root),L"directory is reported as a directory");
  Check(PathFileExistsLong(file),L"file exists");
  Check(!PathIsDirectoryLong(file),L"file is not reported as a directory");
  Check(!PathFileExistsLong(missing),L"missing file does not exist");
  Check(!PathIsDirectoryLong(missing),L"missing path is not a directory");

  find = PathFindFirstFile(pattern,&data);
  if (find == INVALID_HANDLE_VALUE) {
    Check(FALSE,L"wildcard search finds the file");
  }
  else {
    Check(lstrcmpiW(data.cFileName,L"sample.txt") == 0,
          L"wildcard search returns the expected file");
    FindClose(find);
  }

  Check(PathFindFirstFile(missing,&data) == INVALID_HANDLE_VALUE,
        L"missing wildcard returns INVALID_HANDLE_VALUE");

  attributes = PathGetFileAttributes(file);
  Check(attributes != INVALID_FILE_ATTRIBUTES &&
        (attributes & FILE_ATTRIBUTE_DIRECTORY) == 0,
        L"file attributes describe a normal file");
  Check(PathSetFileAttributes(file,FILE_ATTRIBUTE_READONLY),
        L"read-only attribute is set");
  attributes = PathGetFileAttributes(file);
  Check((attributes & FILE_ATTRIBUTE_READONLY) != 0,
        L"read-only attribute is visible");
  Check(PathSetFileAttributes(file,FILE_ATTRIBUTE_NORMAL),
        L"attributes are restored");
  Check(PathGetFileAttributes(missing) == INVALID_FILE_ATTRIBUTES,
        L"missing path has no attributes");

  UnitRemoveTree(root);
  return UnitFinish();
}
