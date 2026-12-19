// uses: ParallelIO.c, Worker.c, PathHelper.c
//
// Large UTF-16 write/read round trips across chunk boundaries: multi-byte
// UTF-8 including a surrogate pair is written as little-endian with a BOM and
// big-endian with a BOM, then converted back and compared with the source.

#include "unit_test.h"
#include "ParallelIO.h"

#define PATTERN "abc\xC3\xA9\xE4\xB8\xAD\xF0\x9F\x98\x80\n"
#define PATTERN_SIZE ((SIZE_T)(sizeof(PATTERN) - 1))
#define REPEAT_COUNT 330000

static BOOL ReadWholeFile(const WCHAR *path,BYTE **data,SIZE_T *size)
{
  HANDLE handle = CreateFileW(path,GENERIC_READ,
                     FILE_SHARE_READ | FILE_SHARE_WRITE,NULL,
                     OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
  LARGE_INTEGER length;
  BYTE *buffer;
  DWORD got = 0;

  *data = NULL;
  *size = 0;
  if (handle == INVALID_HANDLE_VALUE)
    return FALSE;
  if (!GetFileSizeEx(handle,&length) || length.QuadPart <= 0 ||
      (ULONGLONG)length.QuadPart > (ULONGLONG)(SIZE_T)-1) {
    CloseHandle(handle);
    return FALSE;
  }
  buffer = (BYTE *)HeapAlloc(GetProcessHeap(),0,(SIZE_T)length.QuadPart);
  if (buffer == NULL) {
    CloseHandle(handle);
    return FALSE;
  }
  if (!ReadFile(handle,buffer,(DWORD)length.QuadPart,&got,NULL) ||
      got != (DWORD)length.QuadPart) {
    HeapFree(GetProcessHeap(),0,buffer);
    CloseHandle(handle);
    return FALSE;
  }
  CloseHandle(handle);
  *data = buffer;
  *size = (SIZE_T)got;
  return TRUE;
}

static BOOL RoundTrip(const WCHAR *file,const char *input,SIZE_T inputSize,
                      BOOL reverse)
{
  HANDLE handle;
  DWORD error = 77;
  BYTE *encoded = NULL;
  SIZE_T encodedSize = 0;
  char *decoded = NULL;
  DWORD decodedSize = 0;
  BOOL unicodeError = TRUE;
  BOOL ok;
  static const BYTE bomLE[2] = { 0xFF, 0xFE };
  static const BYTE bomBE[2] = { 0xFE, 0xFF };

  handle = CreateFileW(file,GENERIC_READ | GENERIC_WRITE,0,NULL,
                       CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
  if (handle == INVALID_HANDLE_VALUE)
    return FALSE;

  ok = PIO_WriteUtf16(handle,input,inputSize,reverse,TRUE,&error) &&
       error == 0;
  CloseHandle(handle);
  if (!ok)
    return FALSE;

  if (!ReadWholeFile(file,&encoded,&encodedSize))
    return FALSE;

  ok = encodedSize > 2 &&
       memcmp(encoded,reverse ? bomBE : bomLE,2) == 0 &&
       PIO_Utf16ToUtf8(encoded,encodedSize,reverse,TRUE,
         &decoded,&decodedSize,&unicodeError,&error) &&
       !unicodeError && error == 0 &&
       decoded != NULL && decodedSize == (DWORD)inputSize &&
       memcmp(decoded,input,inputSize) == 0;

  if (decoded != NULL)
    GlobalFree(decoded);
  HeapFree(GetProcessHeap(),0,encoded);
  return ok;
}

int wmain(void)
{
  WCHAR root[MAX_PATH_LONG];
  WCHAR file[MAX_PATH_LONG];
  SIZE_T inputSize = PATTERN_SIZE * REPEAT_COUNT;
  char *input;
  SIZE_T offset;

  if (!UnitCreateTempDir(root,_countof(root),L"pioutf16rt"))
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
        L"round-trip sample spans several chunks");
  Check(RoundTrip(file,input,inputSize,FALSE),
        L"large little-endian UTF-16 round trip preserves the text");
  Check(RoundTrip(file,input,inputSize,TRUE),
        L"large big-endian UTF-16 round trip preserves the text");

  // A small all-ASCII sample exercises the other side of the chunk threshold.
  Check(RoundTrip(file,"plain ASCII text",16,FALSE),
        L"short ASCII UTF-16 round trip preserves the text");

  HeapFree(GetProcessHeap(),0,input);
  UnitRemoveTree(root);
  return UnitFinish();
}
