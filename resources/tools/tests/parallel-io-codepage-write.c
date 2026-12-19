// uses: ParallelIO.c, Worker.c, PathHelper.c
//
// Large parallel codepage write: a multi-megabyte UTF-8 input containing
// multibyte characters is converted to CP932 across many chunks and compared
// with a single Win32 conversion of the whole input.

#include "unit_test.h"
#include "ParallelIO.h"

#ifndef CP_932
#define CP_932 932
#endif

#define PATTERN "A\xE3\x81\x82\xE4\xB8\xAD\n"
#define PATTERN_SIZE ((SIZE_T)(sizeof(PATTERN) - 1))
#define REPEAT_COUNT 420000

static BOOL FileMatches(const WCHAR *path,const void *expected,SIZE_T size)
{
  HANDLE handle = CreateFileW(path,GENERIC_READ,
                     FILE_SHARE_READ | FILE_SHARE_WRITE,NULL,
                     OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
  BYTE buffer[65536];
  const BYTE *expect = (const BYTE *)expected;
  SIZE_T offset = 0;
  BOOL ok = TRUE;

  if (handle == INVALID_HANDLE_VALUE)
    return FALSE;

  while (offset < size) {
    DWORD want = (size - offset > sizeof(buffer)) ?
                 (DWORD)sizeof(buffer) : (DWORD)(size - offset);
    DWORD got = 0;
    if (!ReadFile(handle,buffer,want,&got,NULL) || got != want ||
        memcmp(buffer,expect + offset,want) != 0) {
      ok = FALSE;
      break;
    }
    offset += got;
  }
  if (ok) {
    DWORD extra = 0;
    if (ReadFile(handle,buffer,1,&extra,NULL) && extra != 0)
      ok = FALSE;
  }
  CloseHandle(handle);
  return ok;
}

int wmain(void)
{
  WCHAR root[MAX_PATH_LONG];
  WCHAR file[MAX_PATH_LONG];
  SIZE_T inputSize = PATTERN_SIZE * REPEAT_COUNT;
  char *input;
  WCHAR *wide = NULL;
  char *expected = NULL;
  SIZE_T offset;
  int wideLength;
  int expectedSize;
  BOOL dataLoss = TRUE;
  DWORD error = 77;
  HANDLE handle;
  BOOL ok;

  if (!UnitCreateTempDir(root,_countof(root),L"piocpwrite"))
    return 1;
  swprintf_s(file,_countof(file),L"%ls\\out.bin",root);

  input = (char *)HeapAlloc(GetProcessHeap(),0,inputSize);
  if (input == NULL) {
    UnitRemoveTree(root);
    return 1;
  }
  for (offset = 0; offset + PATTERN_SIZE <= inputSize; offset += PATTERN_SIZE)
    memcpy(input + offset,PATTERN,PATTERN_SIZE);

  Check(inputSize > (SIZE_T)3 * 1024 * 1024,
        L"sample spans several conversion chunks");

  wideLength = MultiByteToWideChar(CP_UTF8,0,input,(int)inputSize,NULL,0);
  Check(wideLength > 0,L"reference UTF-8 decode succeeds");
  if (wideLength <= 0) {
    HeapFree(GetProcessHeap(),0,input);
    UnitRemoveTree(root);
    return 1;
  }
  wide = (WCHAR *)HeapAlloc(GetProcessHeap(),0,
                            (size_t)wideLength * sizeof(WCHAR));
  if (wide == NULL ||
      MultiByteToWideChar(CP_UTF8,0,input,(int)inputSize,
                          wide,wideLength) != wideLength) {
    Check(FALSE,L"reference UTF-16 conversion succeeds");
    if (wide != NULL)
      HeapFree(GetProcessHeap(),0,wide);
    HeapFree(GetProcessHeap(),0,input);
    UnitRemoveTree(root);
    return 1;
  }
  expectedSize = WideCharToMultiByte(CP_932,0,wide,wideLength,
                                     NULL,0,NULL,NULL);
  if (expectedSize <= 0) {
    Check(FALSE,L"reference CP932 size calculation succeeds");
    HeapFree(GetProcessHeap(),0,wide);
    HeapFree(GetProcessHeap(),0,input);
    UnitRemoveTree(root);
    return 1;
  }
  expected = (char *)HeapAlloc(GetProcessHeap(),0,(size_t)expectedSize);
  if (expected == NULL) {
    HeapFree(GetProcessHeap(),0,wide);
    HeapFree(GetProcessHeap(),0,input);
    UnitRemoveTree(root);
    return 1;
  }
  Check(WideCharToMultiByte(CP_932,0,wide,wideLength,expected,
          expectedSize,NULL,NULL) == expectedSize,
        L"reference CP932 conversion succeeds");
  HeapFree(GetProcessHeap(),0,wide);

  handle = CreateFileW(file,GENERIC_READ | GENERIC_WRITE,0,NULL,
                       CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
  Check(handle != INVALID_HANDLE_VALUE,L"output file opened");
  dataLoss = TRUE;
  error = 77;
  ok = handle != INVALID_HANDLE_VALUE &&
       PIO_WriteCodepage(handle,input,inputSize,932,FALSE,
                         &dataLoss,&error);
  if (handle != INVALID_HANDLE_VALUE)
    CloseHandle(handle);
  Check(ok && error == 0 && !dataLoss,
        L"large mapped CP932 write succeeds without data loss");
  Check(ok && FileMatches(file,expected,(SIZE_T)expectedSize),
        L"large CP932 output matches the reference conversion");

  // A write-only handle forces the chunked fallback and must match as well.
  handle = CreateFileW(file,GENERIC_WRITE,0,NULL,
                       OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
  Check(handle != INVALID_HANDLE_VALUE,L"output reopened write-only");
  dataLoss = TRUE;
  error = 77;
  ok = handle != INVALID_HANDLE_VALUE &&
       PIO_WriteCodepage(handle,input,inputSize,932,FALSE,
                         &dataLoss,&error);
  if (handle != INVALID_HANDLE_VALUE)
    CloseHandle(handle);
  Check(ok && error == 0 && !dataLoss,
        L"large write-only CP932 fallback succeeds");
  Check(ok && FileMatches(file,expected,(SIZE_T)expectedSize),
        L"large fallback CP932 output matches the reference conversion");

  HeapFree(GetProcessHeap(),0,expected);
  HeapFree(GetProcessHeap(),0,input);
  UnitRemoveTree(root);
  return UnitFinish();
}
