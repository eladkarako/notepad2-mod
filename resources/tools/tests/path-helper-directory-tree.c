// uses: PathHelper.c
//
// PathCreateDirectoryTree creates every missing component, including a tree
// longer than MAX_PATH, and succeeds when the tree already exists.

#include "unit_test.h"
#include "PathHelper.h"

static void RemoveDeepTree(const WCHAR *root)
{
  WCHAR extended[MAX_PATH_LONG];
  size_t i;

  if (!PathToExtendedPath(root,extended,_countof(extended)))
    return;
  for (i = wcslen(extended); i > 7; i--) {
    WCHAR saved = extended[i];
    extended[i] = L'\0';
    RemoveDirectoryW(extended);
    extended[i] = saved;
  }
  RemoveDirectoryW(extended);
}

int wmain(void)
{
  WCHAR root[MAX_PATH_LONG];
  WCHAR deep[MAX_PATH_LONG];
  WCHAR extended[MAX_PATH_LONG];

  if (!UnitCreateTempDir(root,_countof(root),L"tree"))
    return 1;

  wcscpy_s(deep,_countof(deep),root);
  wcscat_s(deep,_countof(deep),L"\\one\\two\\three");
  Check(PathCreateDirectoryTree(deep),
        L"nested short tree is created");
  Check(PathIsDirectoryLong(deep),
        L"created leaf is a directory");
  Check(PathCreateDirectoryTree(deep),
        L"creating an existing tree succeeds");
  Check(PathCreateDirectoryTree(root),
        L"creating the root again succeeds");

  UnitBuildDeepPath(root,deep,_countof(deep),10);
  Check(wcslen(deep) > MAX_PATH,
        L"deep test path exceeds MAX_PATH");
  Check(PathCreateDirectoryTree(deep),
        L"deep directory tree is created");
  Check(PathIsDirectoryLong(deep),
        L"deep leaf is a directory");
  Check(PathToExtendedPath(deep,extended,_countof(extended)) &&
        GetFileAttributesW(extended) != INVALID_FILE_ATTRIBUTES,
        L"deep leaf exists through the extended API");

  Check(!PathCreateDirectoryTree(L""),
        L"empty path is rejected");
  Check(!PathCreateDirectoryTree(NULL),
        L"null path is rejected");

  RemoveDeepTree(deep);
  RemoveDeepTree(root);
  return UnitFinish();
}
