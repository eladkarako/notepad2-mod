// uses: ParallelIO.c Worker.c PathHelper.c
//
// Multipart file I/O tests: mapped input, chunked UTF-16/UTF-8/DBCS/codepage
// conversion across the 1 MiB boundaries, mapped and fallback writers, and the
// lossy-codepage preflight that must leave the file untouched.
// Built and run by `node tools.js test`.

#include <windows.h>
#include <stdio.h>
#include <string.h>
#include "ParallelIO.h"
#include "Worker.h"

#define MIB ((SIZE_T)1024 * 1024)

static int g_failures = 0;

static void Check(BOOL bCondition, LPCWSTR pszWhat)
{
  if (bCondition)
    wprintf(L"ok   %ls\n",pszWhat);
  else {
    wprintf(L"FAIL %ls\n",pszWhat);
    g_failures++;
  }
}

static BOOL MakeTempPath(WCHAR *pszPath, DWORD cchPath, LPCWSTR pszName)
{
  WCHAR szDir[MAX_PATH + 1];
  DWORD cchDir = GetTempPathW(MAX_PATH + 1,szDir);

  if (cchDir == 0 || cchDir >= MAX_PATH + 1)
    return FALSE;

  int n = _snwprintf_s(pszPath,(size_t)cchPath,_TRUNCATE,
            L"%lsnotepad2-pio-%lu-%ls.tmp",szDir,
            (unsigned long)GetCurrentProcessId(),pszName);
  return n > 0;
}

static BOOL CreateFileWithData(LPCWSTR pszPath, const void *pvData, SIZE_T cbData)
{
  HANDLE hFile;
  const BYTE *pb = (const BYTE *)pvData;
  SIZE_T done = 0;
  BOOL bOk = TRUE;

  hFile = CreateFileW(pszPath,GENERIC_WRITE,0,NULL,CREATE_ALWAYS,
            FILE_ATTRIBUTE_NORMAL,NULL);
  if (hFile == INVALID_HANDLE_VALUE)
    return FALSE;

  while (done < cbData) {
    SIZE_T left = cbData - done;
    DWORD dwWant = (left > MIB) ? (DWORD)MIB : (DWORD)left;
    DWORD dwWrote = 0;

    if (!WriteFile(hFile,pb + done,dwWant,&dwWrote,NULL) || dwWrote != dwWant) {
      bOk = FALSE;
      break;
    }
    done += dwWrote;
  }

  CloseHandle(hFile);
  if (!bOk)
    DeleteFileW(pszPath);
  return bOk;
}

static BYTE *ReadFileWithData(LPCWSTR pszPath, SIZE_T *pcbData)
{
  HANDLE hFile;
  LARGE_INTEGER liSize;
  BYTE *pb;
  SIZE_T cbData;
  SIZE_T done = 0;

  *pcbData = 0;

  hFile = CreateFileW(pszPath,GENERIC_READ,FILE_SHARE_READ|FILE_SHARE_WRITE,
            NULL,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,NULL);
  if (hFile == INVALID_HANDLE_VALUE)
    return NULL;

  if (!GetFileSizeEx(hFile,&liSize) || liSize.QuadPart < 0 ||
      (ULONGLONG)liSize.QuadPart > (ULONGLONG)(SIZE_T)-1) {
    CloseHandle(hFile);
    return NULL;
  }

  cbData = (SIZE_T)liSize.QuadPart;
  pb = (BYTE *)HeapAlloc(GetProcessHeap(),0,cbData ? cbData : 1);
  if (pb == NULL) {
    CloseHandle(hFile);
    return NULL;
  }

  while (done < cbData) {
    SIZE_T left = cbData - done;
    DWORD dwWant = (left > MIB) ? (DWORD)MIB : (DWORD)left;
    DWORD dwRead = 0;

    if (!ReadFile(hFile,pb + done,dwWant,&dwRead,NULL) || dwRead != dwWant) {
      HeapFree(GetProcessHeap(),0,pb);
      CloseHandle(hFile);
      return NULL;
    }
    done += dwRead;
  }

  CloseHandle(hFile);
  *pcbData = cbData;
  return pb;
}

static char *RefCodepageToUtf8(const char *pszData, SIZE_T cbData, UINT uCodePage,
                               SIZE_T *pcbOut)
{
  int cchWide;
  int cbOut;
  WCHAR *pWide;
  char *pszOut;

  *pcbOut = 0;
  if (cbData > (SIZE_T)INT_MAX)
    return NULL;

  cchWide = MultiByteToWideChar(uCodePage,0,pszData,(int)cbData,NULL,0);
  if (cchWide <= 0)
    return NULL;

  pWide = (WCHAR *)HeapAlloc(GetProcessHeap(),0,(SIZE_T)cchWide * sizeof(WCHAR));
  if (pWide == NULL)
    return NULL;

  if (MultiByteToWideChar(uCodePage,0,pszData,(int)cbData,pWide,cchWide) != cchWide) {
    HeapFree(GetProcessHeap(),0,pWide);
    return NULL;
  }

  cbOut = WideCharToMultiByte(CP_UTF8,0,pWide,cchWide,NULL,0,NULL,NULL);
  if (cbOut <= 0) {
    HeapFree(GetProcessHeap(),0,pWide);
    return NULL;
  }

  pszOut = (char *)HeapAlloc(GetProcessHeap(),0,(SIZE_T)cbOut);
  if (pszOut == NULL) {
    HeapFree(GetProcessHeap(),0,pWide);
    return NULL;
  }

  if (WideCharToMultiByte(CP_UTF8,0,pWide,cchWide,pszOut,cbOut,NULL,NULL) != cbOut) {
    HeapFree(GetProcessHeap(),0,pszOut);
    HeapFree(GetProcessHeap(),0,pWide);
    return NULL;
  }

  HeapFree(GetProcessHeap(),0,pWide);
  *pcbOut = (SIZE_T)cbOut;
  return pszOut;
}

static char *RefUtf8ToCodepage(const char *pszUtf8, SIZE_T cbUtf8, UINT uCodePage,
                               DWORD dwFlags, SIZE_T *pcbOut)
{
  int cchWide;
  int cbOut;
  WCHAR *pWide;
  char *pszOut;
  BOOL bUsedDefault = FALSE;

  *pcbOut = 0;
  if (cbUtf8 > (SIZE_T)INT_MAX)
    return NULL;

  cchWide = MultiByteToWideChar(CP_UTF8,0,pszUtf8,(int)cbUtf8,NULL,0);
  if (cchWide <= 0)
    return NULL;

  pWide = (WCHAR *)HeapAlloc(GetProcessHeap(),0,(SIZE_T)cchWide * sizeof(WCHAR));
  if (pWide == NULL)
    return NULL;

  if (MultiByteToWideChar(CP_UTF8,0,pszUtf8,(int)cbUtf8,pWide,cchWide) != cchWide) {
    HeapFree(GetProcessHeap(),0,pWide);
    return NULL;
  }

  cbOut = WideCharToMultiByte(uCodePage,dwFlags,pWide,cchWide,NULL,0,NULL,
            (dwFlags & WC_NO_BEST_FIT_CHARS) ? &bUsedDefault : NULL);
  if (cbOut <= 0) {
    HeapFree(GetProcessHeap(),0,pWide);
    return NULL;
  }

  pszOut = (char *)HeapAlloc(GetProcessHeap(),0,(SIZE_T)cbOut);
  if (pszOut == NULL) {
    HeapFree(GetProcessHeap(),0,pWide);
    return NULL;
  }

  bUsedDefault = FALSE;
  if (WideCharToMultiByte(uCodePage,dwFlags,pWide,cchWide,pszOut,cbOut,NULL,
        (dwFlags & WC_NO_BEST_FIT_CHARS) ? &bUsedDefault : NULL) != cbOut) {
    HeapFree(GetProcessHeap(),0,pszOut);
    HeapFree(GetProcessHeap(),0,pWide);
    return NULL;
  }

  HeapFree(GetProcessHeap(),0,pWide);
  *pcbOut = (SIZE_T)cbOut;
  return pszOut;
}

static BOOL CheckFileEquals(LPCWSTR pszPath, const void *pvExpected,
                            SIZE_T cbExpected, LPCWSTR pszWhat)
{
  SIZE_T cbActual = 0;
  BYTE *pbActual = ReadFileWithData(pszPath,&cbActual);
  BOOL bOk = (pbActual != NULL && cbActual == cbExpected &&
              (cbExpected == 0 || memcmp(pbActual,pvExpected,cbExpected) == 0));

  if (pbActual != NULL)
    HeapFree(GetProcessHeap(),0,pbActual);
  Check(bOk,pszWhat);
  return bOk;
}

static void TestInput(const WCHAR *pszPath)
{
  BYTE *pbData;
  SIZE_T cbData = 2 * MIB + 12345;
  SIZE_T i;
  PIOINPUT input;
  DWORD dwError = 0;

  pbData = (BYTE *)HeapAlloc(GetProcessHeap(),0,cbData);
  if (pbData == NULL) {
    Check(FALSE,L"allocate input sample");
    return;
  }
  for (i = 0; i < cbData; i++)
    pbData[i] = (BYTE)((i * 31 + 7) & 0xFF);

  Check(CreateFileWithData(pszPath,pbData,cbData),L"create input file");
  Check(PIOInput_Open(pszPath,&input,&dwError) && input.cbData == cbData &&
        input.hFile != INVALID_HANDLE_VALUE,L"open input file");
  Check(PIOInput_Map(&input,&dwError) && input.pbData != NULL &&
        memcmp(input.pbData,pbData,cbData) == 0,L"map input file");
  PIOInput_Close(&input);
  Check(input.hFile == INVALID_HANDLE_VALUE && input.pbData == NULL,
        L"close input file");

  Check(CreateFileWithData(pszPath,NULL,0),L"create empty input file");
  dwError = 0;
  Check(PIOInput_Open(pszPath,&input,&dwError) && input.cbData == 0,
        L"open empty input file");
  Check(PIOInput_Map(&input,&dwError) && input.pbData == NULL,
        L"map empty input file");
  PIOInput_Close(&input);

  DeleteFileW(pszPath);
  dwError = 0;
  Check(!PIOInput_Open(pszPath,&input,&dwError) && dwError != 0,
        L"open missing input file fails");

  HeapFree(GetProcessHeap(),0,pbData);
}

static void TestCopyText(const BYTE *pbData, SIZE_T cbData)
{
  char *pszText = NULL;
  DWORD cbText = 0;
  DWORD dwError = 0;
  BOOL bPadding = TRUE;
  SIZE_T i;

  Check(PIO_CopyText(pbData,cbData,&pszText,&cbText,&dwError) &&
        pszText != NULL && cbText == (DWORD)cbData &&
        memcmp(pszText,pbData,cbData) == 0,L"copy text across chunks");
  if (pszText != NULL) {
    for (i = cbData; i < cbData + 16; i++) {
      if ((BYTE)((const BYTE *)pszText)[i] != 0) {
        bPadding = FALSE;
        break;
      }
    }
    GlobalFree(pszText);
  }
  else
    bPadding = FALSE;
  Check(bPadding,L"copy text keeps zero padding");

  pszText = (char *)1;
  cbText = 1;
  Check(PIO_CopyText(pbData,0,&pszText,&cbText,&dwError) &&
        pszText == NULL && cbText == 0,L"copy empty text");
}

static void TestUtf16(const WCHAR *pszPath)
{
  const SIZE_T mainUnits = (SIZE_T)512 * 1024 + 2000;
  const SIZE_T boundary = (SIZE_T)512 * 1024;
  WCHAR *pWide;
  WCHAR *pText;
  BYTE *pbLE;
  BYTE *pbBE;
  SIZE_T i;
  char *pszExpected;
  int cbExpected;
  char *pszOut = NULL;
  DWORD cbOut = 0;
  BOOL bUnicodeErr = TRUE;
  DWORD dwError = 0;
  BOOL bSplitOk = TRUE;

  pWide = (WCHAR *)HeapAlloc(GetProcessHeap(),0,(mainUnits + 1) * sizeof(WCHAR));
  if (pWide == NULL) {
    Check(FALSE,L"allocate UTF-16 sample");
    return;
  }
  pText = pWide + 1;
  pWide[0] = 0xFEFF;
  for (i = 0; i < mainUnits; i++)
    pText[i] = (WCHAR)(0x20 + (i % 0x50));
  pText[1] = 0x00E9;
  pText[2] = 0x4E2D;

  // Put a valid surrogate pair across the first 1 MiB input boundary.
  pText[boundary - 1] = 0xD83D;
  pText[boundary] = 0xDE00;

  cbExpected = WideCharToMultiByte(CP_UTF8,0,pText,(int)mainUnits,NULL,0,NULL,NULL);
  pszExpected = (char *)HeapAlloc(GetProcessHeap(),0,(SIZE_T)(cbExpected > 0 ? cbExpected : 1));
  if (cbExpected <= 0 || pszExpected == NULL ||
      WideCharToMultiByte(CP_UTF8,0,pText,(int)mainUnits,pszExpected,cbExpected,
        NULL,NULL) != cbExpected) {
    Check(FALSE,L"build UTF-16 expected text");
    HeapFree(GetProcessHeap(),0,pWide);
    if (pszExpected != NULL)
      HeapFree(GetProcessHeap(),0,pszExpected);
    return;
  }

  pbLE = (BYTE *)pWide;
  Check(PIO_Utf16ToUtf8(pbLE,(mainUnits + 1) * sizeof(WCHAR),FALSE,TRUE,
        &pszOut,&cbOut,&bUnicodeErr,&dwError) &&
        !bUnicodeErr && pszOut != NULL && cbOut == (DWORD)cbExpected &&
        memcmp(pszOut,pszExpected,(SIZE_T)cbExpected) == 0,
        L"UTF-16LE with BOM and split surrogate pair");
  if (pszOut != NULL)
    GlobalFree(pszOut);
  pszOut = NULL;

  pbBE = (BYTE *)HeapAlloc(GetProcessHeap(),0,(mainUnits + 1) * sizeof(WCHAR));
  if (pbBE == NULL) {
    Check(FALSE,L"allocate UTF-16BE sample");
  }
  else {
    const BYTE *pBytes = (const BYTE *)pWide;
    for (i = 0; i < (mainUnits + 1) * sizeof(WCHAR); i += 2) {
      pbBE[i] = pBytes[i + 1];
      pbBE[i + 1] = pBytes[i];
    }
    bUnicodeErr = TRUE;
    dwError = 0;
    Check(PIO_Utf16ToUtf8(pbBE,(mainUnits + 1) * sizeof(WCHAR),TRUE,TRUE,
          &pszOut,&cbOut,&bUnicodeErr,&dwError) &&
          !bUnicodeErr && pszOut != NULL && cbOut == (DWORD)cbExpected &&
          memcmp(pszOut,pszExpected,(SIZE_T)cbExpected) == 0,
          L"UTF-16BE with BOM");
    if (pszOut != NULL)
      GlobalFree(pszOut);
    HeapFree(GetProcessHeap(),0,pbBE);
  }
  pszOut = NULL;

  // An odd trailing byte is treated as one more code unit value.
  {
    const BYTE odd[3] = { 'A', 0, 'B' };
    bUnicodeErr = TRUE;
    dwError = 0;
    Check(PIO_Utf16ToUtf8(odd,sizeof(odd),FALSE,FALSE,
          &pszOut,&cbOut,&bUnicodeErr,&dwError) &&
          !bUnicodeErr && pszOut != NULL && cbOut == 2 &&
          memcmp(pszOut,"AB",2) == 0,L"UTF-16 odd trailing byte");
    if (pszOut != NULL)
      GlobalFree(pszOut);
  }

  // BOM-only input converts to empty UTF-8 text.
  {
    const WCHAR bom = 0xFEFF;
    pszOut = NULL;
    cbOut = 99;
    bUnicodeErr = TRUE;
    dwError = 0;
    bSplitOk = PIO_Utf16ToUtf8((const BYTE *)&bom,sizeof(bom),FALSE,TRUE,
                 &pszOut,&cbOut,&bUnicodeErr,&dwError);
    Check(bSplitOk && !bUnicodeErr && cbOut == 0 &&
          (pszOut == NULL || pszOut[0] == '\0'),L"UTF-16 BOM-only text");
    if (pszOut != NULL)
      GlobalFree(pszOut);
  }

  HeapFree(GetProcessHeap(),0,pszExpected);
  HeapFree(GetProcessHeap(),0,pWide);
  (void)pszPath;
}

static void TestCodepageRead(void)
{
  SIZE_T cb1252 = MIB + 12345;
  BYTE *p1252;
  SIZE_T i;
  SIZE_T cbRef = 0;
  char *pszRef;
  char *pszOut = NULL;
  DWORD cbOut = 0;
  DWORD dwError = 0;

  p1252 = (BYTE *)HeapAlloc(GetProcessHeap(),0,cb1252);
  if (p1252 == NULL) {
    Check(FALSE,L"allocate CP1252 sample");
    return;
  }
  for (i = 0; i < cb1252; i++)
    p1252[i] = (i & 1) ? 0xE9 : 'A';

  pszRef = RefCodepageToUtf8((const char *)p1252,cb1252,1252,&cbRef);
  Check(pszRef != NULL &&
        PIO_CodepageToUtf8((const char *)p1252,cb1252,1252,
          &pszOut,&cbOut,&dwError) &&
        pszOut != NULL && cbOut == (DWORD)cbRef &&
        memcmp(pszOut,pszRef,cbRef) == 0,L"CP1252 conversion across chunks");
  if (pszOut != NULL)
    GlobalFree(pszOut);
  if (pszRef != NULL)
    HeapFree(GetProcessHeap(),0,pszRef);
  pszOut = NULL;

  // Shift-JIS: alternating ASCII and two-byte characters straddle the 1 MiB
  // boundary inside a lead/trail pair.
  {
    SIZE_T cb932 = MIB + 1000;
    BYTE *p932 = (BYTE *)HeapAlloc(GetProcessHeap(),0,cb932);
    if (p932 == NULL)
      Check(FALSE,L"allocate CP932 sample");
    else {
      for (i = 0; i < cb932; i++)
        p932[i] = 'A';
      for (i = 1; i + 1 < cb932; i += 2) {
        p932[i] = 0x82;
        p932[i + 1] = 0xA0;
      }
      cbRef = 0;
      pszRef = RefCodepageToUtf8((const char *)p932,cb932,932,&cbRef);
      cbOut = 0;
      dwError = 0;
      Check(pszRef != NULL &&
            PIO_CodepageToUtf8((const char *)p932,cb932,932,
              &pszOut,&cbOut,&dwError) &&
            pszOut != NULL && cbOut == (DWORD)cbRef &&
            memcmp(pszOut,pszRef,cbRef) == 0,L"CP932 DBCS boundary conversion");
      if (pszOut != NULL)
        GlobalFree(pszOut);
      if (pszRef != NULL)
        HeapFree(GetProcessHeap(),0,pszRef);
      HeapFree(GetProcessHeap(),0,p932);
    }
  }
  pszOut = NULL;

  // UTF-7 is stateful and uses the serial path.
  {
    static const char utf8[] = "Hello \xC3\xA9 world";
    WCHAR wide[32];
    int cchWide = MultiByteToWideChar(CP_UTF8,0,utf8,(int)sizeof(utf8) - 1,wide,32);
    char utf7[64];
    int cb7 = WideCharToMultiByte(CP_UTF7,0,wide,cchWide,utf7,64,NULL,NULL);
    cbRef = 0;
    cbOut = 0;
    dwError = 0;
    pszOut = NULL;
    Check(cb7 > 0 &&
          PIO_CodepageToUtf8(utf7,(SIZE_T)cb7,CP_UTF7,
            &pszOut,&cbOut,&dwError) &&
          pszOut != NULL && cbOut == sizeof(utf8) - 1 &&
          memcmp(pszOut,utf8,sizeof(utf8) - 1) == 0,L"UTF-7 serial conversion");
    if (pszOut != NULL)
      GlobalFree(pszOut);
  }

  if (IsValidCodePage(54936)) {
    static const WCHAR wide[] = { 'A', 0x4E2D, 0xD83D, 0xDE00 };
    char gb[32];
    int cbGb = WideCharToMultiByte(54936,0,wide,4,gb,32,NULL,NULL);
    cbRef = 0;
    cbOut = 0;
    dwError = 0;
    pszOut = NULL;
    pszRef = RefCodepageToUtf8(gb,(SIZE_T)(cbGb > 0 ? cbGb : 0),54936,&cbRef);
    Check(cbGb > 0 && pszRef != NULL &&
          PIO_CodepageToUtf8(gb,(SIZE_T)cbGb,54936,
            &pszOut,&cbOut,&dwError) &&
          pszOut != NULL && cbOut == (DWORD)cbRef &&
          memcmp(pszOut,pszRef,cbRef) == 0,L"GB18030 conversion");
    if (pszOut != NULL)
      GlobalFree(pszOut);
    if (pszRef != NULL)
      HeapFree(GetProcessHeap(),0,pszRef);
  }

  HeapFree(GetProcessHeap(),0,p1252);
}

static void TestConvertText(void)
{
  const SIZE_T cRepeat = MIB / 4 + 123;
  const SIZE_T cbText = cRepeat * 4;
  static const char szUnit[4] = { 'A', (char)0xC3, (char)0xA9, 'B' };
  char *pszText;
  char *pszOut = NULL;
  DWORD cbOut = 0;
  DWORD dwError = 0;
  SIZE_T i;
  SIZE_T cbRef = 0;
  char *pszRef;

  pszText = (char *)HeapAlloc(GetProcessHeap(),0,cbText);
  if (pszText == NULL) {
    Check(FALSE,L"allocate convert sample");
    return;
  }
  for (i = 0; i < cRepeat; i++)
    memcpy(pszText + i * sizeof(szUnit),szUnit,sizeof(szUnit));

  // UTF-8 to CP1252 across the 1 MiB boundaries.
  pszRef = RefUtf8ToCodepage(pszText,cbText,1252,0,&cbRef);
  Check(pszRef != NULL &&
        PIO_ConvertText(pszText,cbText,CP_UTF8,1252,
          &pszOut,&cbOut,&dwError) &&
        pszOut != NULL && cbOut == (DWORD)cbRef &&
        memcmp(pszOut,pszRef,cbRef) == 0,L"convert UTF-8 to CP1252 across chunks");
  if (pszOut != NULL)
    GlobalFree(pszOut);
  pszOut = NULL;

  // CP1252 back to UTF-8 across the 1 MiB boundaries.
  if (pszRef != NULL) {
    SIZE_T cbRefUtf8 = 0;
    char *pszRefUtf8 = RefCodepageToUtf8(pszRef,cbRef,1252,&cbRefUtf8);
    cbOut = 0;
    dwError = 0;
    Check(pszRefUtf8 != NULL &&
          PIO_ConvertText(pszRef,cbRef,1252,CP_UTF8,
            &pszOut,&cbOut,&dwError) &&
          pszOut != NULL && cbOut == (DWORD)cbRefUtf8 &&
          memcmp(pszOut,pszRefUtf8,cbRefUtf8) == 0 &&
          pszOut[cbOut] == '\0',L"convert CP1252 to UTF-8 across chunks");
    if (pszOut != NULL)
      GlobalFree(pszOut);
    if (pszRefUtf8 != NULL)
      HeapFree(GetProcessHeap(),0,pszRefUtf8);
    pszOut = NULL;
    HeapFree(GetProcessHeap(),0,pszRef);
  }

  // UTF-8 to Shift-JIS, splitting only at UTF-8 character starts.
  {
    const char *pszJp = "\xE3\x81\x82";
    SIZE_T cRepeatJp = (MIB / 3) + 55;
    SIZE_T cbJpText = cRepeatJp * 3;
    char *pszJpText = (char *)HeapAlloc(GetProcessHeap(),0,cbJpText);
    if (pszJpText == NULL)
      Check(FALSE,L"allocate convert CP932 sample");
    else {
      for (i = 0; i < cRepeatJp; i++)
        memcpy(pszJpText + i * 3,pszJp,3);
      pszRef = RefUtf8ToCodepage(pszJpText,cbJpText,932,0,&cbRef);
      cbOut = 0;
      dwError = 0;
      Check(pszRef != NULL &&
            PIO_ConvertText(pszJpText,cbJpText,CP_UTF8,932,
              &pszOut,&cbOut,&dwError) &&
            pszOut != NULL && cbOut == (DWORD)cbRef &&
            memcmp(pszOut,pszRef,cbRef) == 0,L"convert UTF-8 to CP932 across chunks");
      if (pszOut != NULL)
        GlobalFree(pszOut);
      pszOut = NULL;
      if (pszRef != NULL) {
        char *pszRefUtf8;
        SIZE_T cbRefUtf8 = 0;
        pszRefUtf8 = RefCodepageToUtf8(pszRef,cbRef,932,&cbRefUtf8);
        cbOut = 0;
        dwError = 0;
        Check(pszRefUtf8 != NULL &&
              PIO_ConvertText(pszRef,cbRef,932,CP_UTF8,
                &pszOut,&cbOut,&dwError) &&
              pszOut != NULL && cbOut == (DWORD)cbRefUtf8 &&
              memcmp(pszOut,pszRefUtf8,cbRefUtf8) == 0,
              L"convert CP932 to UTF-8 across chunks");
        if (pszOut != NULL)
          GlobalFree(pszOut);
        pszOut = NULL;
        if (pszRefUtf8 != NULL)
          HeapFree(GetProcessHeap(),0,pszRefUtf8);
        HeapFree(GetProcessHeap(),0,pszRef);
      }
      HeapFree(GetProcessHeap(),0,pszJpText);
    }
  }

  // Stateful UTF-7 uses the serial whole-buffer path.
  {
    static const char utf8[] = "Hello \xC3\xA9 world";
    WCHAR wide[32];
    char utf7[64];
    int cchWide = MultiByteToWideChar(CP_UTF8,0,utf8,(int)sizeof(utf8) - 1,wide,32);
    int cb7 = WideCharToMultiByte(CP_UTF7,0,wide,cchWide,utf7,64,NULL,NULL);
    cbOut = 0;
    dwError = 0;
    Check(cb7 > 0 &&
          PIO_ConvertText(utf7,(SIZE_T)cb7,CP_UTF7,CP_UTF8,
            &pszOut,&cbOut,&dwError) &&
          pszOut != NULL && cbOut == sizeof(utf8) - 1 &&
          memcmp(pszOut,utf8,sizeof(utf8) - 1) == 0,L"convert UTF-7 serial");
    if (pszOut != NULL)
      GlobalFree(pszOut);
    pszOut = NULL;
  }

  // Same code page is a plain copy; empty input yields empty output.
  cbOut = 0;
  dwError = 0;
  Check(PIO_ConvertText("abc",3,1252,1252,&pszOut,&cbOut,&dwError) &&
        pszOut != NULL && cbOut == 3 && memcmp(pszOut,"abc",3) == 0,
        L"convert same code page copies");
  if (pszOut != NULL)
    GlobalFree(pszOut);
  pszOut = NULL;
  cbOut = 0;
  dwError = 0;
  Check(PIO_ConvertText("",0,CP_UTF8,1252,&pszOut,&cbOut,&dwError) &&
        pszOut == NULL && cbOut == 0,L"convert empty text");

  HeapFree(GetProcessHeap(),0,pszText);
}

static void OpenSaveHandle(LPCWSTR pszPath, DWORD dwAccess, HANDLE *phFile)
{
  *phFile = CreateFileW(pszPath,dwAccess,FILE_SHARE_READ|FILE_SHARE_WRITE,
              NULL,OPEN_ALWAYS,FILE_ATTRIBUTE_NORMAL,NULL);
}

static void TestWriteRaw(const WCHAR *pszPath, const BYTE *pbData, SIZE_T cbData)
{
  static const BYTE bom[3] = { 0xEF, 0xBB, 0xBF };
  BYTE *pbExpected;
  SIZE_T cbExpected = cbData + sizeof(bom);
  HANDLE hFile = INVALID_HANDLE_VALUE;
  DWORD dwError = 0;
  BOOL bOk;

  // Start with a longer file so truncation is exercised too.
  {
    BYTE *pbBig = (BYTE *)HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,cbData + 2 * MIB);
    if (pbBig != NULL) {
      CreateFileWithData(pszPath,pbBig,cbData + 2 * MIB);
      HeapFree(GetProcessHeap(),0,pbBig);
    }
  }

  OpenSaveHandle(pszPath,GENERIC_READ|GENERIC_WRITE,&hFile);
  bOk = (hFile != INVALID_HANDLE_VALUE &&
         PIO_WriteRaw(hFile,(const char *)pbData,cbData,bom,sizeof(bom),&dwError));
  if (hFile != INVALID_HANDLE_VALUE)
    CloseHandle(hFile);
  Check(bOk,L"write raw mapped with BOM and truncate");

  pbExpected = (BYTE *)HeapAlloc(GetProcessHeap(),0,cbExpected);
  if (pbExpected == NULL)
    Check(FALSE,L"allocate raw expected");
  else {
    memcpy(pbExpected,bom,sizeof(bom));
    memcpy(pbExpected + sizeof(bom),pbData,cbData);
    CheckFileEquals(pszPath,pbExpected,cbExpected,L"raw mapped file contents");
    HeapFree(GetProcessHeap(),0,pbExpected);
  }

  // A write-only handle cannot be mapped, so the writer uses positioned
  // sequential WriteFile calls instead.
  OpenSaveHandle(pszPath,GENERIC_WRITE,&hFile);
  dwError = 0;
  bOk = (hFile != INVALID_HANDLE_VALUE &&
         PIO_WriteRaw(hFile,(const char *)pbData,cbData,bom,sizeof(bom),&dwError));
  if (hFile != INVALID_HANDLE_VALUE)
    CloseHandle(hFile);
  Check(bOk,L"write raw fallback with BOM");

  // Empty output with no prefix truncates to zero bytes.
  OpenSaveHandle(pszPath,GENERIC_READ|GENERIC_WRITE,&hFile);
  dwError = 0;
  bOk = (hFile != INVALID_HANDLE_VALUE &&
         PIO_WriteRaw(hFile,NULL,0,NULL,0,&dwError));
  if (hFile != INVALID_HANDLE_VALUE)
    CloseHandle(hFile);
  Check(bOk,L"write empty raw file");
  CheckFileEquals(pszPath,NULL,0,L"empty raw file contents");
}

static void TestWriteUtf16(const WCHAR *pszPath)
{
  const char *pszUnit = "A\xC3\xA9\xE4\xB8\xAD\xF0\x9F\x98\x80";
  const SIZE_T cbUnit = sizeof("A\xC3\xA9\xE4\xB8\xAD\xF0\x9F\x98\x80") - 1;
  SIZE_T cRepeat = (MIB / cbUnit) + 137;
  SIZE_T cbText = cRepeat * cbUnit;
  char *pszText;
  SIZE_T i;
  int cchWide;
  WCHAR *pWide;
  BYTE *pbExpected;
  SIZE_T cbExpected;
  HANDLE hFile = INVALID_HANDLE_VALUE;
  DWORD dwError = 0;
  BOOL bOk;

  pszText = (char *)HeapAlloc(GetProcessHeap(),0,cbText);
  if (pszText == NULL) {
    Check(FALSE,L"allocate UTF-8 save sample");
    return;
  }
  for (i = 0; i < cRepeat; i++)
    memcpy(pszText + i * cbUnit,pszUnit,cbUnit);

  cchWide = MultiByteToWideChar(CP_UTF8,0,pszText,(int)cbText,NULL,0);
  pWide = (WCHAR *)HeapAlloc(GetProcessHeap(),0,(SIZE_T)(cchWide > 0 ? cchWide : 1) * sizeof(WCHAR));
  if (cchWide <= 0 || pWide == NULL ||
      MultiByteToWideChar(CP_UTF8,0,pszText,(int)cbText,pWide,cchWide) != cchWide) {
    Check(FALSE,L"build UTF-16 save expected");
    HeapFree(GetProcessHeap(),0,pszText);
    if (pWide != NULL)
      HeapFree(GetProcessHeap(),0,pWide);
    return;
  }

  cbExpected = 2 + (SIZE_T)cchWide * sizeof(WCHAR);
  pbExpected = (BYTE *)HeapAlloc(GetProcessHeap(),0,cbExpected);
  if (pbExpected == NULL) {
    Check(FALSE,L"allocate UTF-16 expected bytes");
    HeapFree(GetProcessHeap(),0,pszText);
    HeapFree(GetProcessHeap(),0,pWide);
    return;
  }
  pbExpected[0] = 0xFF;
  pbExpected[1] = 0xFE;
  memcpy(pbExpected + 2,pWide,(SIZE_T)cchWide * sizeof(WCHAR));

  OpenSaveHandle(pszPath,GENERIC_READ|GENERIC_WRITE,&hFile);
  bOk = (hFile != INVALID_HANDLE_VALUE &&
         PIO_WriteUtf16(hFile,pszText,cbText,FALSE,TRUE,&dwError));
  if (hFile != INVALID_HANDLE_VALUE)
    CloseHandle(hFile);
  Check(bOk,L"write UTF-16LE mapped");
  CheckFileEquals(pszPath,pbExpected,cbExpected,L"UTF-16LE file contents");

  // Big-endian with BOM swaps each WCHAR in the mapped destination.
  pbExpected[0] = 0xFE;
  pbExpected[1] = 0xFF;
  for (i = 0; i < (SIZE_T)cchWide * sizeof(WCHAR); i += 2) {
    BYTE t = pbExpected[2 + i];
    pbExpected[2 + i] = pbExpected[3 + i];
    pbExpected[3 + i] = t;
  }

  OpenSaveHandle(pszPath,GENERIC_READ|GENERIC_WRITE,&hFile);
  dwError = 0;
  bOk = (hFile != INVALID_HANDLE_VALUE &&
         PIO_WriteUtf16(hFile,pszText,cbText,TRUE,TRUE,&dwError));
  if (hFile != INVALID_HANDLE_VALUE)
    CloseHandle(hFile);
  Check(bOk,L"write UTF-16BE mapped");
  CheckFileEquals(pszPath,pbExpected,cbExpected,L"UTF-16BE file contents");

  // Small fallback through a write-only handle.
  OpenSaveHandle(pszPath,GENERIC_WRITE,&hFile);
  dwError = 0;
  bOk = (hFile != INVALID_HANDLE_VALUE &&
         PIO_WriteUtf16(hFile,pszUnit,cbUnit,FALSE,TRUE,&dwError));
  if (hFile != INVALID_HANDLE_VALUE)
    CloseHandle(hFile);
  Check(bOk,L"write UTF-16 fallback");

  HeapFree(GetProcessHeap(),0,pbExpected);
  HeapFree(GetProcessHeap(),0,pWide);
  HeapFree(GetProcessHeap(),0,pszText);
}

static void TestWriteCodepage(const WCHAR *pszPath)
{
  const SIZE_T cRepeat = MIB / 4 + 123;
  const SIZE_T cbText = cRepeat * 4;
  static const char szUnit[4] = { 'A', (char)0xC3, (char)0xA9, 'B' };
  char *pszText;
  SIZE_T i;
  SIZE_T cbRef = 0;
  char *pszRef;
  HANDLE hFile = INVALID_HANDLE_VALUE;
  DWORD dwError = 0;
  BOOL bDataLoss = TRUE;
  BOOL bOk;

  pszText = (char *)HeapAlloc(GetProcessHeap(),0,cbText);
  if (pszText == NULL) {
    Check(FALSE,L"allocate codepage save sample");
    return;
  }
  for (i = 0; i < cRepeat; i++)
    memcpy(pszText + i * sizeof(szUnit),szUnit,sizeof(szUnit));

  // Lossless CP1252 write, mapped in parallel.
  pszRef = RefUtf8ToCodepage(pszText,cbText,1252,0,&cbRef);
  OpenSaveHandle(pszPath,GENERIC_READ|GENERIC_WRITE,&hFile);
  bOk = (hFile != INVALID_HANDLE_VALUE && pszRef != NULL &&
         PIO_WriteCodepage(hFile,pszText,cbText,1252,FALSE,&bDataLoss,&dwError) &&
         !bDataLoss);
  if (hFile != INVALID_HANDLE_VALUE)
    CloseHandle(hFile);
  Check(bOk,L"write lossless CP1252 mapped");
  if (pszRef != NULL)
    CheckFileEquals(pszPath,pszRef,cbRef,L"CP1252 file contents");
  if (pszRef != NULL)
    HeapFree(GetProcessHeap(),0,pszRef);

  // A character that CP1252 cannot represent leaves the file untouched until
  // the caller allows data loss.
  {
    static const char *pszLossy = "AB\xE4\xB8\xAD" "C";
    static const char szSentinel[] = "KEEP THIS";
    SIZE_T cbSentinel = sizeof(szSentinel) - 1;

    CreateFileWithData(pszPath,szSentinel,cbSentinel);
    OpenSaveHandle(pszPath,GENERIC_READ|GENERIC_WRITE,&hFile);
    dwError = 0;
    bDataLoss = FALSE;
    bOk = (hFile != INVALID_HANDLE_VALUE &&
           !PIO_WriteCodepage(hFile,pszLossy,strlen(pszLossy),1252,FALSE,
             &bDataLoss,&dwError));
    Check(bOk && bDataLoss,L"lossy CP1252 write reports data loss");
    CheckFileEquals(pszPath,szSentinel,cbSentinel,L"lossy preflight leaves file untouched");

    pszRef = RefUtf8ToCodepage(pszLossy,strlen(pszLossy),1252,
               WC_NO_BEST_FIT_CHARS,&cbRef);
    dwError = 0;
    bDataLoss = TRUE;
    bOk = (hFile != INVALID_HANDLE_VALUE && pszRef != NULL &&
           PIO_WriteCodepage(hFile,pszLossy,strlen(pszLossy),1252,TRUE,
             &bDataLoss,&dwError) && !bDataLoss);
    if (hFile != INVALID_HANDLE_VALUE)
      CloseHandle(hFile);
    Check(bOk,L"lossy CP1252 write allowed");
    if (pszRef != NULL) {
      CheckFileEquals(pszPath,pszRef,cbRef,L"lossy CP1252 file contents");
      HeapFree(GetProcessHeap(),0,pszRef);
    }
  }

  // DBCS writer, with multibyte UTF-8 characters split at boundaries.
  {
    const char *pszJp = "\xE3\x81\x82";
    SIZE_T cbJp = 3;
    SIZE_T cRepeat = (MIB / cbJp) + 55;
    SIZE_T cbJpText = cRepeat * cbJp;
    char *pszJpText = (char *)HeapAlloc(GetProcessHeap(),0,cbJpText);
    if (pszJpText == NULL)
      Check(FALSE,L"allocate CP932 save sample");
    else {
      for (i = 0; i < cRepeat; i++)
        memcpy(pszJpText + i * cbJp,pszJp,cbJp);
      pszRef = RefUtf8ToCodepage(pszJpText,cbJpText,932,0,&cbRef);
      OpenSaveHandle(pszPath,GENERIC_READ|GENERIC_WRITE,&hFile);
      dwError = 0;
      bDataLoss = TRUE;
      bOk = (hFile != INVALID_HANDLE_VALUE && pszRef != NULL &&
             PIO_WriteCodepage(hFile,pszJpText,cbJpText,932,FALSE,
               &bDataLoss,&dwError) && !bDataLoss);
      if (hFile != INVALID_HANDLE_VALUE)
        CloseHandle(hFile);
      Check(bOk,L"write CP932 mapped");
      if (pszRef != NULL) {
        CheckFileEquals(pszPath,pszRef,cbRef,L"CP932 file contents");
        HeapFree(GetProcessHeap(),0,pszRef);
      }
      HeapFree(GetProcessHeap(),0,pszJpText);
    }
  }

  // Stateful UTF-7 uses the single-chunk conversion path.
  {
    const char *pszUtf7Text = "Hello \xC3\xA9 world";
    SIZE_T cbUtf7Text = strlen(pszUtf7Text);
    pszRef = RefUtf8ToCodepage(pszUtf7Text,cbUtf7Text,CP_UTF7,0,&cbRef);
    OpenSaveHandle(pszPath,GENERIC_READ|GENERIC_WRITE,&hFile);
    dwError = 0;
    bDataLoss = TRUE;
    bOk = (hFile != INVALID_HANDLE_VALUE && pszRef != NULL &&
           PIO_WriteCodepage(hFile,pszUtf7Text,cbUtf7Text,CP_UTF7,FALSE,
             &bDataLoss,&dwError) && !bDataLoss);
    if (hFile != INVALID_HANDLE_VALUE)
      CloseHandle(hFile);
    Check(bOk,L"write UTF-7");
    if (pszRef != NULL) {
      CheckFileEquals(pszPath,pszRef,cbRef,L"UTF-7 file contents");
      HeapFree(GetProcessHeap(),0,pszRef);
    }
  }

  if (IsValidCodePage(54936)) {
    const char *pszGb = "A\xE4\xB8\xAD\xF0\x9F\x98\x80";
    SIZE_T cbGb = strlen(pszGb);
    pszRef = RefUtf8ToCodepage(pszGb,cbGb,54936,0,&cbRef);
    OpenSaveHandle(pszPath,GENERIC_READ|GENERIC_WRITE,&hFile);
    dwError = 0;
    bDataLoss = TRUE;
    bOk = (hFile != INVALID_HANDLE_VALUE && pszRef != NULL &&
           PIO_WriteCodepage(hFile,pszGb,cbGb,54936,FALSE,
             &bDataLoss,&dwError) && !bDataLoss);
    if (hFile != INVALID_HANDLE_VALUE)
      CloseHandle(hFile);
    Check(bOk,L"write GB18030");
    if (pszRef != NULL) {
      CheckFileEquals(pszPath,pszRef,cbRef,L"GB18030 file contents");
      HeapFree(GetProcessHeap(),0,pszRef);
    }
  }

  // Fallback write through a write-only handle.
  pszRef = RefUtf8ToCodepage(pszText,1024,1252,0,&cbRef);
  OpenSaveHandle(pszPath,GENERIC_WRITE,&hFile);
  dwError = 0;
  bDataLoss = TRUE;
  bOk = (hFile != INVALID_HANDLE_VALUE && pszRef != NULL &&
         PIO_WriteCodepage(hFile,pszText,1024,1252,FALSE,&bDataLoss,&dwError) &&
         !bDataLoss);
  if (hFile != INVALID_HANDLE_VALUE)
    CloseHandle(hFile);
  Check(bOk,L"write codepage fallback");
  if (pszRef != NULL) {
    CheckFileEquals(pszPath,pszRef,cbRef,L"codepage fallback contents");
    HeapFree(GetProcessHeap(),0,pszRef);
  }

  HeapFree(GetProcessHeap(),0,pszText);
}

int wmain(void)
{
  WCHAR szInput[260];
  WCHAR szUtf16[260];
  WCHAR szRaw[260];
  WCHAR szUtf16Save[260];
  WCHAR szCodepage[260];
  BYTE *pbCopy;
  SIZE_T cbCopy = 2 * MIB + 12345;
  SIZE_T i;

  if (!MakeTempPath(szInput,260,L"input") ||
      !MakeTempPath(szUtf16,260,L"utf16") ||
      !MakeTempPath(szRaw,260,L"raw") ||
      !MakeTempPath(szUtf16Save,260,L"utf16save") ||
      !MakeTempPath(szCodepage,260,L"codepage")) {
    wprintf(L"FAIL create temporary paths\n");
    return 1;
  }

  TestInput(szInput);

  pbCopy = (BYTE *)HeapAlloc(GetProcessHeap(),0,cbCopy);
  if (pbCopy == NULL)
    Check(FALSE,L"allocate copy sample");
  else {
    for (i = 0; i < cbCopy; i++)
      pbCopy[i] = (BYTE)((i * 17 + 3) & 0xFF);
    TestCopyText(pbCopy,cbCopy);
    TestWriteRaw(szRaw,pbCopy,cbCopy);
    HeapFree(GetProcessHeap(),0,pbCopy);
  }

  TestUtf16(szUtf16);
  TestCodepageRead();
  TestConvertText();
  TestWriteUtf16(szUtf16Save);
  TestWriteCodepage(szCodepage);

  WorkerParallel_Shutdown();

  DeleteFileW(szInput);
  DeleteFileW(szUtf16);
  DeleteFileW(szRaw);
  DeleteFileW(szUtf16Save);
  DeleteFileW(szCodepage);

  return (g_failures == 0) ? 0 : 1;
}
