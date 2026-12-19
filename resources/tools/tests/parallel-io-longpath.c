// uses: ParallelIO.c, Worker.c, PathHelper.c
//
// Parallel input on a path beyond MAX_PATH: PIOInput_Open maps a file deep in
// a long directory tree, exposes its contents and reports a missing deep file
// as an open error.

#include "unit_test.h"
#include "ParallelIO.h"
#include "PathHelper.h"

#define DEEP_SEGMENTS 10

static const char kPayload[] = "Long path payload \xC3\xA9\xE4\xB8\xAD\n";

int wmain(void)
{
  WCHAR root[MAX_PATH];
  WCHAR deep[MAX_PATH_LONG];
  WCHAR file[MAX_PATH_LONG];
  WCHAR missing[MAX_PATH_LONG];
  WCHAR extended[MAX_PATH_LONG];
  PIOINPUT input;
  DWORD error = 77;
  HANDLE handle;
  DWORD written = 0;
  BOOL ok;
  int i;

  if (GetTempPathW(_countof(root),root) == 0 ||
      wcscat_s(root,_countof(root),L"notepad2-piolong") != 0 ||
      !CreateDirectoryW(root,NULL)) {
    if (GetLastError() != ERROR_ALREADY_EXISTS)
      return 1;
  }

  UnitBuildDeepPath(root,deep,_countof(deep),DEEP_SEGMENTS);
  Check(wcslen(deep) >= MAX_PATH,L"deep path exceeds MAX_PATH");
  Check(PathCreateDirectoryTree(deep),L"deep directory tree created");

  swprintf_s(file,_countof(file),L"%ls\\payload.bin",deep);
  handle = PathCreateFile(file,GENERIC_WRITE,0,NULL,CREATE_ALWAYS,
                          FILE_ATTRIBUTE_NORMAL,NULL);
  Check(handle != INVALID_HANDLE_VALUE && WriteFile(handle,kPayload,
          (DWORD)(sizeof(kPayload) - 1),&written,NULL) &&
        written == sizeof(kPayload) - 1,
        L"deep payload file written");
  if (handle != INVALID_HANDLE_VALUE)
    CloseHandle(handle);

  ZeroMemory(&input,sizeof(input));
  ok = PIOInput_Open(file,&input,&error);
  Check(ok && error == 0 && input.hFile != INVALID_HANDLE_VALUE,
        L"PIOInput_Open opens a path beyond MAX_PATH");
  Check(ok && input.cbData == sizeof(kPayload) - 1,
        L"long-path input reports the file size");
  error = 77;
  ok = ok && PIOInput_Map(&input,&error);
  Check(ok && error == 0 && input.pbData != NULL &&
        input.cbData == sizeof(kPayload) - 1 &&
        memcmp(input.pbData,kPayload,sizeof(kPayload) - 1) == 0,
        L"long-path input maps and exposes the payload");
  PIOInput_Close(&input);
  Check(input.hFile == INVALID_HANDLE_VALUE && input.pbData == NULL &&
        !input.bMapped,L"long-path input closes cleanly");

  swprintf_s(missing,_countof(missing),L"%ls\\absent.bin",deep);
  error = 0;
  Check(!PIOInput_Open(missing,&input,&error) &&
        (error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND),
        L"missing long-path input records the open error");

  if (PathToExtendedPath(file,extended,_countof(extended)))
    DeleteFileW(extended);
  for (i = 0; i < DEEP_SEGMENTS + 1; i++) {
    if (PathToExtendedPath(deep,extended,_countof(extended)))
      RemoveDirectoryW(extended);
    if (!PathRemoveFileSpecLong(deep,_countof(deep)))
      break;
  }
  RemoveDirectoryW(root);
  return UnitFinish();
}
