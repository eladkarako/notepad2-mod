/******************************************************************************
*
* Notepad2-mod
*
* ParallelIO.c
*   Multipart file reader and writer
*
* See README.md for more information about this source code.
* See LICENSE for details about distribution and modification.
*
******************************************************************************/

#include <windows.h>
#include <limits.h>
#include <string.h>
#include "PathHelper.h"
#include "Worker.h"
#include "ParallelIO.h"


#define PIO_CHUNK_BYTES ((SIZE_T)1024 * 1024)


static void PioSetError(DWORD *pdwError, DWORD dwError)
{
  if (pdwError != NULL)
    *pdwError = dwError;
}

static void PioTaskError(LONG volatile *plError, DWORD dwError)
{
  if (dwError == 0)
    dwError = ERROR_GEN_FAILURE;
  InterlockedCompareExchange((LONG volatile *)plError,(LONG)dwError,0);
}

static BOOL PioAddOverflow(SIZE_T a, SIZE_T b, SIZE_T *pResult)
{
  if (a > ((SIZE_T)-1) - b)
    return TRUE;
  *pResult = a + b;
  return FALSE;
}


//=============================================================================
//
//  Input file mapping
//
BOOL PIOInput_Open(LPCWSTR pszFile, LPPIOINPUT pInput, DWORD *pdwError)
{
  LARGE_INTEGER liSize;

  ZeroMemory(pInput,sizeof(PIOINPUT));
  pInput->hFile = INVALID_HANDLE_VALUE;
  PioSetError(pdwError,0);

  pInput->hFile = PathCreateFile(pszFile,
                       GENERIC_READ,
                       FILE_SHARE_READ|FILE_SHARE_WRITE,
                       NULL,
                       OPEN_EXISTING,
                       FILE_ATTRIBUTE_NORMAL,
                       NULL);
  if (pInput->hFile == INVALID_HANDLE_VALUE) {
    PioSetError(pdwError,GetLastError());
    return FALSE;
  }

  if (!GetFileSizeEx(pInput->hFile,&liSize)) {
    DWORD dwError = GetLastError();
    CloseHandle(pInput->hFile);
    pInput->hFile = INVALID_HANDLE_VALUE;
    PioSetError(pdwError,dwError);
    return FALSE;
  }

  if (liSize.QuadPart < 0 ||
      (ULONGLONG)liSize.QuadPart > (ULONGLONG)MAXDWORD ||
      (ULONGLONG)liSize.QuadPart > (ULONGLONG)(SIZE_T)-1) {
    CloseHandle(pInput->hFile);
    pInput->hFile = INVALID_HANDLE_VALUE;
    PioSetError(pdwError,ERROR_FILE_TOO_LARGE);
    return FALSE;
  }

  pInput->cbData = (SIZE_T)liSize.QuadPart;
  return TRUE;
}

// Called after PIOInput_Open() has checked the size limit. Mapping is the
// preferred path: detection scans and codec workers read the file pages
// directly. If mapping fails for any reason the file is read into a heap
// buffer instead, so network shares and unusual file systems keep working.
BOOL PIOInput_Map(LPPIOINPUT pInput, DWORD *pdwError)
{
  HANDLE hMapping;
  const BYTE *pbView;
  BYTE *pbOwned;
  SIZE_T done;

  PioSetError(pdwError,0);

  if (pInput->cbData == 0) {
    pInput->pbData = NULL;
    return TRUE;
  }

  hMapping = CreateFileMappingW(pInput->hFile,NULL,PAGE_READONLY,
                  (DWORD)(((ULONGLONG)pInput->cbData) >> 32),
                  (DWORD)(pInput->cbData & 0xFFFFFFFF),
                  NULL);
  if (hMapping != NULL) {
    pbView = (const BYTE *)MapViewOfFile(hMapping,FILE_MAP_READ,0,0,0);
    CloseHandle(hMapping);
    if (pbView != NULL) {
      pInput->pbData = pbView;
      pInput->bMapped = TRUE;
      return TRUE;
    }
  }

  if (pInput->cbData >= (SIZE_T)-1) {
    PioSetError(pdwError,ERROR_FILE_TOO_LARGE);
    return FALSE;
  }

  pbOwned = (BYTE *)GlobalAlloc(GPTR,pInput->cbData + 1);
  if (pbOwned == NULL) {
    PioSetError(pdwError,ERROR_NOT_ENOUGH_MEMORY);
    return FALSE;
  }

  {
    LARGE_INTEGER liZero;
    liZero.QuadPart = 0;
    SetFilePointerEx(pInput->hFile,liZero,NULL,FILE_BEGIN);
  }

  done = 0;
  while (done < pInput->cbData) {
    DWORD dwWant = (DWORD)(((pInput->cbData - done) > PIO_CHUNK_BYTES)
                    ? PIO_CHUNK_BYTES : (pInput->cbData - done));
    DWORD dwRead = 0;

    if (!ReadFile(pInput->hFile,pbOwned + done,dwWant,&dwRead,NULL)) {
      DWORD dwError = GetLastError();
      GlobalFree(pbOwned);
      PioSetError(pdwError,dwError);
      return FALSE;
    }
    if (dwRead == 0) {
      GlobalFree(pbOwned);
      PioSetError(pdwError,ERROR_HANDLE_EOF);
      return FALSE;
    }
    done += dwRead;
  }

  pInput->pbOwned = pbOwned;
  pInput->pbData = pbOwned;
  pInput->bMapped = FALSE;
  return TRUE;
}

void PIOInput_Close(LPPIOINPUT pInput)
{
  if (pInput == NULL)
    return;

  if (pInput->bMapped && pInput->pbData != NULL)
    UnmapViewOfFile((LPCVOID)pInput->pbData);
  if (pInput->hMapping != NULL)
    CloseHandle(pInput->hMapping);
  if (pInput->pbOwned != NULL)
    GlobalFree(pInput->pbOwned);
  if (pInput->hFile != NULL && pInput->hFile != INVALID_HANDLE_VALUE)
    CloseHandle(pInput->hFile);

  ZeroMemory(pInput,sizeof(PIOINPUT));
  pInput->hFile = INVALID_HANDLE_VALUE;
}


//=============================================================================
//
//  Chunk ranges
//
typedef struct tagPIOSEGMENTS
{
  SIZE_T *pStarts;
  SIZE_T *pLengths;
  UINT   cTasks;

} PIOSEGMENTS, *LPPIOSEGMENTS;

static void PioSegments_Clear(LPPIOSEGMENTS pSegments)
{
  if (pSegments->pStarts != NULL)
    HeapFree(GetProcessHeap(),0,pSegments->pStarts);
  if (pSegments->pLengths != NULL)
    HeapFree(GetProcessHeap(),0,pSegments->pLengths);
  ZeroMemory(pSegments,sizeof(PIOSEGMENTS));
}

static BOOL PioSegments_Alloc(SIZE_T cbData, LPPIOSEGMENTS pSegments,
                              UINT *pcTasks, DWORD *pdwError)
{
  // A boundary adjustment can shorten a non-final chunk by one byte, so size
  // the arrays for chunks of PIO_CHUNK_BYTES - 1.
  SIZE_T minChunk = PIO_CHUNK_BYTES - 1;
  SIZE_T cMax;

  ZeroMemory(pSegments,sizeof(PIOSEGMENTS));
  *pcTasks = 0;
  if (cbData == 0)
    return TRUE;

  cMax = cbData / minChunk;
  if (cbData % minChunk != 0)
    cMax++;
  if (cMax > (SIZE_T)UINT_MAX - 1) {
    PioSetError(pdwError,ERROR_FILE_TOO_LARGE);
    return FALSE;
  }

  pSegments->pStarts = (SIZE_T *)HeapAlloc(GetProcessHeap(),0,
                         cMax * sizeof(SIZE_T));
  pSegments->pLengths = (SIZE_T *)HeapAlloc(GetProcessHeap(),0,
                          cMax * sizeof(SIZE_T));
  if (pSegments->pStarts == NULL || pSegments->pLengths == NULL) {
    PioSegments_Clear(pSegments);
    PioSetError(pdwError,ERROR_NOT_ENOUGH_MEMORY);
    return FALSE;
  }
  *pcTasks = (UINT)cMax;
  return TRUE;
}

// Partitions a byte buffer into tasks of roughly PIO_CHUNK_BYTES. UTF-8
// conversion splits only at character starts so a multi-byte sequence is
// never divided between two worker threads. bWhole keeps a single task for
// stateful code pages such as UTF-7.
static BOOL PioSegments_Build(const char *pszData, SIZE_T cbData,
                              BOOL bAdjustUtf8, BOOL bWhole,
                              LPPIOSEGMENTS pSegments, DWORD *pdwError)
{
  UINT cMax = 0;
  SIZE_T pos;
  UINT count = 0;

  if (!PioSegments_Alloc(cbData,pSegments,&cMax,pdwError))
    return FALSE;
  if (cbData == 0)
    return TRUE;

  if (bWhole) {
    pSegments->pStarts[0] = 0;
    pSegments->pLengths[0] = cbData;
    pSegments->cTasks = 1;
    return TRUE;
  }

  pos = 0;
  while (pos < cbData) {
    SIZE_T end = pos + PIO_CHUNK_BYTES;
    if (end < pos || end > cbData)
      end = cbData;

    if (bAdjustUtf8 && end < cbData) {
      while (end < cbData && ((((BYTE)pszData[end]) & 0xC0) == 0x80))
        end++;
    }
    if (end <= pos)
      end = (pos + 1 <= cbData) ? pos + 1 : cbData;

    pSegments->pStarts[count] = pos;
    pSegments->pLengths[count] = end - pos;
    count++;
    pos = end;
  }

  pSegments->cTasks = count;
  return TRUE;
}

// DBCS input is split by walking the lead/trail pairs from the previous
// valid boundary, so overlapping lead/trail ranges (Shift-JIS) are safe.
static BOOL PioSegments_BuildDbcs(const char *pszData, SIZE_T cbData,
                                  UINT uCodePage, BOOL bDbcs,
                                  LPPIOSEGMENTS pSegments, DWORD *pdwError)
{
  UINT cMax = 0;
  SIZE_T pos;
  UINT count = 0;

  if (!PioSegments_Alloc(cbData,pSegments,&cMax,pdwError))
    return FALSE;
  if (cbData == 0)
    return TRUE;

  pos = 0;
  while (pos < cbData) {
    SIZE_T limit = pos + PIO_CHUNK_BYTES;
    SIZE_T end;

    if (limit < pos || limit > cbData)
      limit = cbData;

    if (!bDbcs)
      end = limit;
    else {
      SIZE_T p = pos;
      while (p < limit) {
        BYTE b = (BYTE)pszData[p];
        if (p + 1 < cbData && IsDBCSLeadByteEx(uCodePage,b)) {
          if (p + 2 > limit)
            break;
          p += 2;
        }
        else
          p++;
      }
      if (p == pos)
        p = (pos + 1 <= limit) ? pos + 1 : limit;
      end = p;
    }

    pSegments->pStarts[count] = pos;
    pSegments->pLengths[count] = end - pos;
    count++;
    pos = end;
  }

  pSegments->cTasks = count;
  return TRUE;
}


//=============================================================================
//
//  Common conversion helpers
//
static BOOL PioAllocText(SIZE_T cbText, char **ppszText, DWORD *pcbText,
                         DWORD *pdwError)
{
  char *pszText;

  if (cbText > (SIZE_T)MAXDWORD - 16) {
    PioSetError(pdwError,ERROR_FILE_TOO_LARGE);
    return FALSE;
  }

  pszText = (char *)GlobalAlloc(GPTR,cbText + 16);
  if (pszText == NULL) {
    PioSetError(pdwError,ERROR_NOT_ENOUGH_MEMORY);
    return FALSE;
  }

  if (ppszText != NULL) {
    *ppszText = pszText;
    if (pcbText != NULL)
      *pcbText = (DWORD)cbText;
  }
  else {
    GlobalFree(pszText);
    if (pcbText != NULL)
      *pcbText = 0;
  }
  return TRUE;
}

static BOOL PioGetWideChunk(const BYTE *pbData, SIZE_T unitIndex, SIZE_T cchUnits,
                            BOOL bReverse, WCHAR **ppTemp, const WCHAR **ppWide,
                            DWORD *pdwError)
{
  WCHAR *pTemp = NULL;

  *ppTemp = NULL;
  if (!bReverse) {
    *ppWide = (const WCHAR *)(pbData + unitIndex * sizeof(WCHAR));
    return TRUE;
  }

  if (cchUnits > 0) {
    SIZE_T i;
    pTemp = (WCHAR *)HeapAlloc(GetProcessHeap(),0,
              cchUnits * sizeof(WCHAR));
    if (pTemp == NULL) {
      PioSetError(pdwError,ERROR_NOT_ENOUGH_MEMORY);
      return FALSE;
    }
    for (i = 0; i < cchUnits; i++) {
      const BYTE *p = pbData + (unitIndex + i) * 2;
      pTemp[i] = (WCHAR)(((WCHAR)p[0] << 8) | (WCHAR)p[1]);
    }
  }
  *ppTemp = pTemp;
  *ppWide = pTemp;
  return TRUE;
}

static WCHAR PioReadUtf16Unit(const BYTE *pbData, SIZE_T unitIndex, BOOL bReverse)
{
  const BYTE *p = pbData + unitIndex * 2;
  if (bReverse)
    return (WCHAR)(((WCHAR)p[0] << 8) | (WCHAR)p[1]);
  return (WCHAR)((WCHAR)p[0] | ((WCHAR)p[1] << 8));
}

static SIZE_T PioUtf8TailSize(BYTE b)
{
  return (b < 0x80) ? 1 : 2;
}

// Code pages whose byte sequences depend on earlier bytes. They cannot be
// divided into independent chunks and use the serial path.
static BOOL PioCodePageIsStateful(UINT uCodePage)
{
  switch (uCodePage) {
    case CP_UTF7:
    case 50220: case 50221: case 50222:
    case 50225: case 50227: case 50229:
      return TRUE;
    default:
      return FALSE;
  }
}

static void PioWriteUtf8Tail(BYTE *pDest, BYTE b)
{
  if (b < 0x80)
    pDest[0] = b;
  else {
    pDest[0] = (BYTE)(0xC0 | (b >> 6));
    pDest[1] = (BYTE)(0x80 | (b & 0x3F));
  }
}


//=============================================================================
//
//  PIO_CopyText()
//
typedef struct tagPIOCOPYCTX
{
  const BYTE *pbSource;
  BYTE *pbDest;
  const SIZE_T *pStarts;
  const SIZE_T *pLengths;

} PIOCOPYCTX, *LPPIOCOPYCTX;

static void PioCopyTask(void *pvContext, UINT iTask)
{
  LPPIOCOPYCTX p = (LPPIOCOPYCTX)pvContext;
  SIZE_T start = p->pStarts[iTask];
  SIZE_T length = p->pLengths[iTask];

  memcpy(p->pbDest + start,p->pbSource + start,length);
}

BOOL PIO_CopyText(const BYTE *pbData, SIZE_T cbData,
                  char **ppszText, DWORD *pcbText, DWORD *pdwError)
{
  PIOSEGMENTS seg;
  PIOCOPYCTX ctx;

  if (ppszText != NULL)
    *ppszText = NULL;
  if (pcbText != NULL)
    *pcbText = 0;
  PioSetError(pdwError,0);

  if (cbData == 0)
    return TRUE;

  if (!PioSegments_Build((const char *)pbData,cbData,FALSE,FALSE,&seg,pdwError))
    return FALSE;

  if (!PioAllocText(cbData,ppszText,pcbText,pdwError)) {
    PioSegments_Clear(&seg);
    return FALSE;
  }
  if (ppszText == NULL) {
    PioSegments_Clear(&seg);
    return TRUE;
  }

  ctx.pbSource = pbData;
  ctx.pbDest = (BYTE *)(*ppszText);
  ctx.pStarts = seg.pStarts;
  ctx.pLengths = seg.pLengths;

  WorkerParallel_For(seg.cTasks,PioCopyTask,&ctx);
  PioSegments_Clear(&seg);
  return TRUE;
}


//=============================================================================
//
//  PIO_Utf16ToUtf8()
//
typedef struct tagPIOUTF16CTX
{
  const BYTE *pbData;
  SIZE_T unitBase;
  SIZE_T totalUnits;
  SIZE_T cbData;
  BOOL bReverse;
  const SIZE_T *pStarts;
  const SIZE_T *pLengths;
  const SIZE_T *pOffsets;
  SIZE_T *pSizes;
  char *pszDest;
  LONG volatile lError;
  LONG volatile lNeedFallback;

} PIOUTF16CTX, *LPPIOUTF16CTX;

static void PioUtf16SizeTask(void *pvContext, UINT iTask)
{
  LPPIOUTF16CTX c = (LPPIOUTF16CTX)pvContext;
  SIZE_T cch = c->pLengths[iTask];
  WCHAR *pTemp = NULL;
  const WCHAR *pWide = NULL;
  DWORD dwError = 0;
  int cb;

  if (InterlockedCompareExchange(&c->lError,0,0) != 0 ||
      InterlockedCompareExchange(&c->lNeedFallback,0,0) != 0)
    return;

  if (!PioGetWideChunk(c->pbData,c->unitBase + c->pStarts[iTask],cch,
                       c->bReverse,&pTemp,&pWide,&dwError)) {
    PioTaskError(&c->lError,dwError);
    return;
  }

  cb = WideCharToMultiByte(CP_UTF8,0,pWide,(int)cch,NULL,0,NULL,NULL);
  if (pTemp != NULL)
    HeapFree(GetProcessHeap(),0,pTemp);

  if (cb <= 0) {
    InterlockedExchange(&c->lNeedFallback,1);
    return;
  }
  c->pSizes[iTask] = (SIZE_T)cb;
}

static void PioUtf16ConvertTask(void *pvContext, UINT iTask)
{
  LPPIOUTF16CTX c = (LPPIOUTF16CTX)pvContext;
  SIZE_T cch = c->pLengths[iTask];
  SIZE_T cbOut = c->pSizes[iTask];
  WCHAR *pTemp = NULL;
  const WCHAR *pWide = NULL;
  DWORD dwError = 0;
  int cb;

  if (InterlockedCompareExchange(&c->lError,0,0) != 0 ||
      InterlockedCompareExchange(&c->lNeedFallback,0,0) != 0)
    return;

  if (!PioGetWideChunk(c->pbData,c->unitBase + c->pStarts[iTask],cch,
                       c->bReverse,&pTemp,&pWide,&dwError)) {
    PioTaskError(&c->lError,dwError);
    return;
  }

  cb = WideCharToMultiByte(CP_UTF8,0,pWide,(int)cch,
         c->pszDest + c->pOffsets[iTask],(int)cbOut,NULL,NULL);
  if (pTemp != NULL)
    HeapFree(GetProcessHeap(),0,pTemp);

  if (cb <= 0) {
    InterlockedExchange(&c->lNeedFallback,1);
    return;
  }
  if ((SIZE_T)cb != cbOut)
    PioTaskError(&c->lError,ERROR_INVALID_DATA);
}

// The original reader converted invalid UTF-16 with CP_ACP and flagged
// bUnicodeErr. Keep that fallback, but only when the UTF-8 pass fails.
static BOOL PioUtf16ToAcp(const BYTE *pbData, SIZE_T cbData, SIZE_T unitBase,
                          SIZE_T mainUnits, BOOL bReverse,
                          char **ppszText, DWORD *pcbText, DWORD *pdwError)
{
  WCHAR *pTemp = NULL;
  const WCHAR *pWide = NULL;
  char *pszOut;
  DWORD dwError = 0;
  int cbOut;
  int cbA;

  if (mainUnits == 0) {
    char *pszEmpty = NULL;
    if (!PioAllocText(0,&pszEmpty,pcbText,pdwError))
      return FALSE;
    if (ppszText != NULL)
      *ppszText = pszEmpty;
    else
      GlobalFree(pszEmpty);
    return TRUE;
  }
  if (mainUnits > (SIZE_T)INT_MAX ||
      mainUnits > (((SIZE_T)-1) / sizeof(WCHAR)) - 1) {
    PioSetError(pdwError,ERROR_FILE_TOO_LARGE);
    return FALSE;
  }

  if (!PioGetWideChunk(pbData,unitBase,mainUnits,bReverse,&pTemp,&pWide,&dwError)) {
    PioSetError(pdwError,dwError);
    return FALSE;
  }

  cbOut = WideCharToMultiByte(CP_ACP,0,pWide,(int)mainUnits,NULL,0,NULL,NULL);
  if (cbOut < 0) {
    if (pTemp != NULL)
      HeapFree(GetProcessHeap(),0,pTemp);
    PioSetError(pdwError,ERROR_NO_UNICODE_TRANSLATION);
    return FALSE;
  }

  if (cbOut == 0) {
    if (pTemp != NULL)
      HeapFree(GetProcessHeap(),0,pTemp);
    if (ppszText != NULL)
      *ppszText = NULL;
    if (pcbText != NULL)
      *pcbText = 0;
    (void)cbData;
    return TRUE;
  }

  pszOut = (char *)GlobalAlloc(GPTR,(SIZE_T)cbOut + 16);
  if (pszOut == NULL) {
    if (pTemp != NULL)
      HeapFree(GetProcessHeap(),0,pTemp);
    PioSetError(pdwError,ERROR_NOT_ENOUGH_MEMORY);
    return FALSE;
  }

  cbA = WideCharToMultiByte(CP_ACP,0,pWide,(int)mainUnits,
          pszOut,cbOut + 1,NULL,NULL);
  if (pTemp != NULL)
    HeapFree(GetProcessHeap(),0,pTemp);

  if (cbA != cbOut) {
    GlobalFree(pszOut);
    PioSetError(pdwError,ERROR_NO_UNICODE_TRANSLATION);
    return FALSE;
  }

  if (ppszText != NULL)
    *ppszText = pszOut;
  else
    GlobalFree(pszOut);
  if (pcbText != NULL)
    *pcbText = (DWORD)cbOut;
  return TRUE;
}

BOOL PIO_Utf16ToUtf8(const BYTE *pbData, SIZE_T cbData,
                     BOOL bReverse, BOOL bSkipBOM,
                     char **ppszText, DWORD *pcbText, BOOL *pbUnicodeErr,
                     DWORD *pdwError)
{
  SIZE_T totalUnits = cbData / 2;
  SIZE_T unitBase = (bSkipBOM && totalUnits > 0) ? 1 : 0;
  SIZE_T mainUnits = totalUnits - unitBase;
  SIZE_T tailSize = 0;
  SIZE_T cbTotal = 0;
  UINT cTasks = 0;
  PIOSEGMENTS seg;
  PIOUTF16CTX ctx;
  SIZE_T *pOffsets = NULL;
  SIZE_T *pSizes = NULL;
  char *pszOut = NULL;
  UINT i;
  BOOL bOk = FALSE;

  if (ppszText != NULL)
    *ppszText = NULL;
  if (pcbText != NULL)
    *pcbText = 0;
  if (pbUnicodeErr != NULL)
    *pbUnicodeErr = FALSE;
  PioSetError(pdwError,0);

  ZeroMemory(&seg,sizeof(seg));
  if (cbData > 0 && (cbData & 1)) {
    BYTE tail = pbData[cbData - 1];
    tailSize = PioUtf8TailSize(tail);
  }

  if (mainUnits > 0) {
    SIZE_T unitsPerChunk = PIO_CHUNK_BYTES / sizeof(WCHAR);
    SIZE_T minUnits = unitsPerChunk - 1;
    SIZE_T maxTasks = mainUnits / minUnits;
    SIZE_T pos = 0;
    UINT count = 0;

    if (mainUnits % minUnits != 0)
      maxTasks++;

    if (maxTasks > (SIZE_T)UINT_MAX - 1) {
      PioSetError(pdwError,ERROR_FILE_TOO_LARGE);
      return FALSE;
    }
    seg.pStarts = (SIZE_T *)HeapAlloc(GetProcessHeap(),0,maxTasks * sizeof(SIZE_T));
    seg.pLengths = (SIZE_T *)HeapAlloc(GetProcessHeap(),0,maxTasks * sizeof(SIZE_T));
    if (seg.pStarts == NULL || seg.pLengths == NULL) {
      PioSegments_Clear(&seg);
      PioSetError(pdwError,ERROR_NOT_ENOUGH_MEMORY);
      return FALSE;
    }
    cTasks = (UINT)maxTasks;

    while (pos < mainUnits) {
      SIZE_T end = pos + unitsPerChunk;
      if (end < pos || end > mainUnits)
        end = mainUnits;
      if (end < mainUnits) {
        WCHAR prev = PioReadUtf16Unit(pbData,unitBase + end - 1,bReverse);
        WCHAR next = PioReadUtf16Unit(pbData,unitBase + end,bReverse);
        if (prev >= 0xD800 && prev <= 0xDBFF &&
            next >= 0xDC00 && next <= 0xDFFF && end > pos + 1)
          end--;
      }
      seg.pStarts[count] = pos;
      seg.pLengths[count] = end - pos;
      count++;
      pos = end;
    }
    seg.cTasks = count;
    cTasks = count;
  }
  else
    cTasks = 0;

  pOffsets = (SIZE_T *)HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,
               (cTasks ? cTasks : 1) * sizeof(SIZE_T));
  pSizes = (SIZE_T *)HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,
             (cTasks ? cTasks : 1) * sizeof(SIZE_T));
  if (pOffsets == NULL || pSizes == NULL) {
    PioSetError(pdwError,ERROR_NOT_ENOUGH_MEMORY);
    goto cleanup;
  }

  ZeroMemory(&ctx,sizeof(ctx));
  ctx.pbData = pbData;
  ctx.unitBase = unitBase;
  ctx.totalUnits = totalUnits;
  ctx.cbData = cbData;
  ctx.bReverse = bReverse;
  ctx.pStarts = seg.pStarts;
  ctx.pLengths = seg.pLengths;
  ctx.pOffsets = pOffsets;
  ctx.pSizes = pSizes;

  if (cTasks > 0) {
    WorkerParallel_For(cTasks,PioUtf16SizeTask,&ctx);

    if (ctx.lNeedFallback) {
      PioSegments_Clear(&seg);
      HeapFree(GetProcessHeap(),0,pOffsets);
      HeapFree(GetProcessHeap(),0,pSizes);
      if (ppszText != NULL)
        *ppszText = NULL;
      if (pcbText != NULL)
        *pcbText = 0;
      if (pbUnicodeErr != NULL)
        *pbUnicodeErr = TRUE;
      return PioUtf16ToAcp(pbData,cbData,unitBase,mainUnits,bReverse,
                           ppszText,pcbText,pdwError);
    }
    if (ctx.lError != 0) {
      PioSetError(pdwError,(DWORD)ctx.lError);
      goto cleanup;
    }
  }

  cbTotal = 0;
  for (i = 0; i < cTasks; i++) {
    pOffsets[i] = cbTotal;
    if (PioAddOverflow(cbTotal,pSizes[i],&cbTotal)) {
      PioSetError(pdwError,ERROR_FILE_TOO_LARGE);
      goto cleanup;
    }
  }
  if (PioAddOverflow(cbTotal,tailSize,&cbTotal)) {
    PioSetError(pdwError,ERROR_FILE_TOO_LARGE);
    goto cleanup;
  }

  if (!PioAllocText(cbTotal,&pszOut,pcbText,pdwError))
    goto cleanup;
  ctx.pszDest = pszOut;

  if (cTasks > 0) {
    WorkerParallel_For(cTasks,PioUtf16ConvertTask,&ctx);

    if (ctx.lNeedFallback) {
      GlobalFree(pszOut);
      pszOut = NULL;
      PioSegments_Clear(&seg);
      HeapFree(GetProcessHeap(),0,pOffsets);
      HeapFree(GetProcessHeap(),0,pSizes);
      if (ppszText != NULL)
        *ppszText = NULL;
      if (pcbText != NULL)
        *pcbText = 0;
      if (pbUnicodeErr != NULL)
        *pbUnicodeErr = TRUE;
      return PioUtf16ToAcp(pbData,cbData,unitBase,mainUnits,bReverse,
                           ppszText,pcbText,pdwError);
    }
    if (ctx.lError != 0) {
      PioSetError(pdwError,(DWORD)ctx.lError);
      goto cleanup;
    }
  }

  if (tailSize > 0) {
    BYTE tail = pbData[cbData - 1];
    PioWriteUtf8Tail((BYTE *)pszOut + cbTotal - tailSize,tail);
  }

  if (ppszText != NULL)
    *ppszText = pszOut;
  else
    GlobalFree(pszOut);
  pszOut = NULL;
  bOk = TRUE;

cleanup:
  if (!bOk) {
    if (pszOut != NULL)
      GlobalFree(pszOut);
    if (ppszText != NULL)
      *ppszText = NULL;
    if (pcbText != NULL)
      *pcbText = 0;
  }
  PioSegments_Clear(&seg);
  if (pOffsets != NULL)
    HeapFree(GetProcessHeap(),0,pOffsets);
  if (pSizes != NULL)
    HeapFree(GetProcessHeap(),0,pSizes);
  return bOk;
}


//=============================================================================
//
//  PIO_CodepageToUtf8()
//
typedef struct tagPIOCPREADCTX
{
  const char *pszData;
  UINT uCodePage;
  const SIZE_T *pStarts;
  const SIZE_T *pLengths;
  const SIZE_T *pOffsets;
  SIZE_T *pSizes;
  char *pszDest;
  LONG volatile lError;

} PIOCPREADCTX, *LPPIOCPREADCTX;

static void PioCpReadSizeTask(void *pvContext, UINT iTask)
{
  LPPIOCPREADCTX c = (LPPIOCPREADCTX)pvContext;
  SIZE_T cbChunk = c->pLengths[iTask];
  const char *pSrc = c->pszData + c->pStarts[iTask];
  WCHAR *pWide;
  int cchWide;
  int cbUtf8;

  if (InterlockedCompareExchange(&c->lError,0,0) != 0)
    return;

  if (cbChunk > (SIZE_T)INT_MAX - 2) {
    PioTaskError(&c->lError,ERROR_FILE_TOO_LARGE);
    return;
  }

  pWide = (WCHAR *)HeapAlloc(GetProcessHeap(),0,
            (cbChunk + 2) * sizeof(WCHAR));
  if (pWide == NULL) {
    PioTaskError(&c->lError,ERROR_NOT_ENOUGH_MEMORY);
    return;
  }

  cchWide = MultiByteToWideChar(c->uCodePage,0,pSrc,(int)cbChunk,
              pWide,(int)(cbChunk + 2));
  if (cchWide <= 0) {
    DWORD dwError = GetLastError();
    HeapFree(GetProcessHeap(),0,pWide);
    if (dwError == 0)
      dwError = ERROR_NO_UNICODE_TRANSLATION;
    PioTaskError(&c->lError,dwError);
    return;
  }

  cbUtf8 = WideCharToMultiByte(CP_UTF8,0,pWide,cchWide,NULL,0,NULL,NULL);
  HeapFree(GetProcessHeap(),0,pWide);
  if (cbUtf8 <= 0) {
    PioTaskError(&c->lError,ERROR_NO_UNICODE_TRANSLATION);
    return;
  }
  c->pSizes[iTask] = (SIZE_T)cbUtf8;
}

static void PioCpReadConvertTask(void *pvContext, UINT iTask)
{
  LPPIOCPREADCTX c = (LPPIOCPREADCTX)pvContext;
  SIZE_T cbChunk = c->pLengths[iTask];
  SIZE_T cbOut = c->pSizes[iTask];
  const char *pSrc = c->pszData + c->pStarts[iTask];
  WCHAR *pWide;
  int cchWide;
  int cbUtf8;

  if (InterlockedCompareExchange(&c->lError,0,0) != 0)
    return;

  if (cbChunk > (SIZE_T)INT_MAX - 2 || cbOut > (SIZE_T)INT_MAX) {
    PioTaskError(&c->lError,ERROR_FILE_TOO_LARGE);
    return;
  }

  pWide = (WCHAR *)HeapAlloc(GetProcessHeap(),0,
            (cbChunk + 2) * sizeof(WCHAR));
  if (pWide == NULL) {
    PioTaskError(&c->lError,ERROR_NOT_ENOUGH_MEMORY);
    return;
  }

  cchWide = MultiByteToWideChar(c->uCodePage,0,pSrc,(int)cbChunk,
              pWide,(int)(cbChunk + 2));
  if (cchWide <= 0) {
    DWORD dwError = GetLastError();
    HeapFree(GetProcessHeap(),0,pWide);
    if (dwError == 0)
      dwError = ERROR_NO_UNICODE_TRANSLATION;
    PioTaskError(&c->lError,dwError);
    return;
  }

  cbUtf8 = WideCharToMultiByte(CP_UTF8,0,pWide,cchWide,
             c->pszDest + c->pOffsets[iTask],(int)cbOut,NULL,NULL);
  HeapFree(GetProcessHeap(),0,pWide);

  if (cbUtf8 <= 0) {
    PioTaskError(&c->lError,ERROR_NO_UNICODE_TRANSLATION);
    return;
  }
  if ((SIZE_T)cbUtf8 != cbOut)
    PioTaskError(&c->lError,ERROR_INVALID_DATA);
}

static BOOL PioCodepageToUtf8Serial(const char *pszData, SIZE_T cbData,
                                    UINT uCodePage,
                                    char **ppszText, DWORD *pcbText,
                                    DWORD *pdwError)
{
  WCHAR *pWide;
  char *pszOut;
  int cchWide;
  int cbOut;
  int cbCheck;

  if (cbData > (SIZE_T)INT_MAX - 2 ||
      cbData > (((SIZE_T)-1) / sizeof(WCHAR)) - 2) {
    PioSetError(pdwError,ERROR_FILE_TOO_LARGE);
    return FALSE;
  }

  pWide = (WCHAR *)HeapAlloc(GetProcessHeap(),0,
            (cbData + 2) * sizeof(WCHAR));
  if (pWide == NULL) {
    PioSetError(pdwError,ERROR_NOT_ENOUGH_MEMORY);
    return FALSE;
  }

  cchWide = MultiByteToWideChar(uCodePage,0,pszData,(int)cbData,
              pWide,(int)(cbData + 2));
  if (cchWide <= 0) {
    DWORD dwError = GetLastError();
    HeapFree(GetProcessHeap(),0,pWide);
    if (dwError == 0)
      dwError = ERROR_NO_UNICODE_TRANSLATION;
    PioSetError(pdwError,dwError);
    return FALSE;
  }

  cbOut = WideCharToMultiByte(CP_UTF8,0,pWide,cchWide,NULL,0,NULL,NULL);
  if (cbOut <= 0) {
    HeapFree(GetProcessHeap(),0,pWide);
    PioSetError(pdwError,ERROR_NO_UNICODE_TRANSLATION);
    return FALSE;
  }

  if (!PioAllocText((SIZE_T)cbOut,&pszOut,NULL,pdwError)) {
    HeapFree(GetProcessHeap(),0,pWide);
    return FALSE;
  }

  cbCheck = WideCharToMultiByte(CP_UTF8,0,pWide,cchWide,pszOut,cbOut,NULL,NULL);
  HeapFree(GetProcessHeap(),0,pWide);

  if (cbCheck != cbOut) {
    GlobalFree(pszOut);
    PioSetError(pdwError,ERROR_NO_UNICODE_TRANSLATION);
    return FALSE;
  }
  if (ppszText != NULL)
    *ppszText = pszOut;
  else
    GlobalFree(pszOut);
  if (pcbText != NULL)
    *pcbText = (DWORD)cbOut;
  return TRUE;
}

BOOL PIO_CodepageToUtf8(const char *pszData, SIZE_T cbData, UINT uCodePage,
                        char **ppszText, DWORD *pcbText, DWORD *pdwError)
{
  CPINFO cpi;
  BOOL bDbcs = FALSE;
  BOOL bSerial = FALSE;
  PIOSEGMENTS seg;
  PIOCPREADCTX ctx;
  SIZE_T *pOffsets = NULL;
  SIZE_T *pSizes = NULL;
  char *pszOut = NULL;
  UINT i;
  BOOL bOk = FALSE;

  if (ppszText != NULL)
    *ppszText = NULL;
  if (pcbText != NULL)
    *pcbText = 0;
  PioSetError(pdwError,0);

  if (cbData == 0)
    return TRUE;

  if (PioCodePageIsStateful(uCodePage))
    bSerial = TRUE;
  else if (!GetCPInfo(uCodePage,&cpi))
    bSerial = TRUE;
  else if (cpi.MaxCharSize > 2)
    bSerial = TRUE;
  else
    bDbcs = (cpi.MaxCharSize == 2);

  if (bSerial)
    return PioCodepageToUtf8Serial(pszData,cbData,uCodePage,
             ppszText,pcbText,pdwError);

  if (!PioSegments_BuildDbcs(pszData,cbData,uCodePage,bDbcs,&seg,pdwError))
    return FALSE;

  pOffsets = (SIZE_T *)HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,
               seg.cTasks * sizeof(SIZE_T));
  pSizes = (SIZE_T *)HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,
             seg.cTasks * sizeof(SIZE_T));
  if (pOffsets == NULL || pSizes == NULL) {
    PioSetError(pdwError,ERROR_NOT_ENOUGH_MEMORY);
    goto cleanup;
  }

  ZeroMemory(&ctx,sizeof(ctx));
  ctx.pszData = pszData;
  ctx.uCodePage = uCodePage;
  ctx.pStarts = seg.pStarts;
  ctx.pLengths = seg.pLengths;
  ctx.pOffsets = pOffsets;
  ctx.pSizes = pSizes;

  WorkerParallel_For(seg.cTasks,PioCpReadSizeTask,&ctx);
  if (ctx.lError != 0) {
    PioSetError(pdwError,(DWORD)ctx.lError);
    goto cleanup;
  }

  {
    SIZE_T cbTotal = 0;
    for (i = 0; i < seg.cTasks; i++) {
      pOffsets[i] = cbTotal;
      if (PioAddOverflow(cbTotal,pSizes[i],&cbTotal)) {
        PioSetError(pdwError,ERROR_FILE_TOO_LARGE);
        goto cleanup;
      }
    }
    if (!PioAllocText(cbTotal,&pszOut,pcbText,pdwError))
      goto cleanup;
  }
  ctx.pszDest = pszOut;

  WorkerParallel_For(seg.cTasks,PioCpReadConvertTask,&ctx);
  if (ctx.lError != 0) {
    PioSetError(pdwError,(DWORD)ctx.lError);
    goto cleanup;
  }

  if (ppszText != NULL)
    *ppszText = pszOut;
  else
    GlobalFree(pszOut);
  pszOut = NULL;
  bOk = TRUE;

cleanup:
  if (!bOk) {
    if (pszOut != NULL)
      GlobalFree(pszOut);
    if (ppszText != NULL)
      *ppszText = NULL;
    if (pcbText != NULL)
      *pcbText = 0;
  }
  PioSegments_Clear(&seg);
  if (pOffsets != NULL)
    HeapFree(GetProcessHeap(),0,pOffsets);
  if (pSizes != NULL)
    HeapFree(GetProcessHeap(),0,pSizes);
  return bOk;
}


//=============================================================================
//
//  PIO_ConvertText()
//
//  Converts an in-memory document between two code pages, replacing the
//  serial whole-buffer MultiByteToWideChar / WideCharToMultiByte pair used
//  when switching the editor between ANSI and UTF-8.
//
typedef struct tagPIOCONVERTCTX
{
  const char *pszData;
  UINT cpSource;
  UINT cpDest;
  const SIZE_T *pStarts;
  const SIZE_T *pLengths;
  const SIZE_T *pOffsets;
  SIZE_T *pSizes;
  char *pszDest;
  LONG volatile lError;

} PIOCONVERTCTX, *LPPIOCONVERTCTX;

static BOOL PioConvertChunkToWide(LPPIOCONVERTCTX c, UINT iTask,
                                  WCHAR *pWide, SIZE_T cchCap,
                                  int *pcchWide, DWORD *pdwError)
{
  SIZE_T cbChunk = c->pLengths[iTask];
  int cchWide;

  if (cbChunk > (SIZE_T)INT_MAX - 2 || cchCap > (SIZE_T)INT_MAX) {
    PioSetError(pdwError,ERROR_FILE_TOO_LARGE);
    return FALSE;
  }

  cchWide = MultiByteToWideChar(c->cpSource,0,
              c->pszData + c->pStarts[iTask],(int)cbChunk,
              pWide,(int)cchCap);
  if (cchWide <= 0) {
    DWORD dwError = GetLastError();
    if (dwError == 0)
      dwError = ERROR_NO_UNICODE_TRANSLATION;
    PioSetError(pdwError,dwError);
    return FALSE;
  }

  *pcchWide = cchWide;
  return TRUE;
}

static void PioConvertSizeTask(void *pvContext, UINT iTask)
{
  LPPIOCONVERTCTX c = (LPPIOCONVERTCTX)pvContext;
  SIZE_T cbChunk = c->pLengths[iTask];
  WCHAR *pWide;
  int cchWide = 0;
  int cbOut;
  DWORD dwError = 0;

  if (InterlockedCompareExchange(&c->lError,0,0) != 0)
    return;

  if (cbChunk > (SIZE_T)INT_MAX - 2) {
    PioTaskError(&c->lError,ERROR_FILE_TOO_LARGE);
    return;
  }

  pWide = (WCHAR *)HeapAlloc(GetProcessHeap(),0,
            (cbChunk + 2) * sizeof(WCHAR));
  if (pWide == NULL) {
    PioTaskError(&c->lError,ERROR_NOT_ENOUGH_MEMORY);
    return;
  }

  if (!PioConvertChunkToWide(c,iTask,pWide,cbChunk + 2,&cchWide,&dwError)) {
    HeapFree(GetProcessHeap(),0,pWide);
    PioTaskError(&c->lError,dwError);
    return;
  }

  cbOut = WideCharToMultiByte(c->cpDest,0,pWide,cchWide,NULL,0,NULL,NULL);
  HeapFree(GetProcessHeap(),0,pWide);
  if (cbOut <= 0) {
    PioTaskError(&c->lError,ERROR_NO_UNICODE_TRANSLATION);
    return;
  }
  c->pSizes[iTask] = (SIZE_T)cbOut;
}

static void PioConvertTask(void *pvContext, UINT iTask)
{
  LPPIOCONVERTCTX c = (LPPIOCONVERTCTX)pvContext;
  SIZE_T cbChunk = c->pLengths[iTask];
  SIZE_T cbOut = c->pSizes[iTask];
  WCHAR *pWide;
  int cchWide = 0;
  int cbGot;
  DWORD dwError = 0;

  if (InterlockedCompareExchange(&c->lError,0,0) != 0)
    return;

  if (cbChunk > (SIZE_T)INT_MAX - 2 || cbOut > (SIZE_T)INT_MAX) {
    PioTaskError(&c->lError,ERROR_FILE_TOO_LARGE);
    return;
  }

  pWide = (WCHAR *)HeapAlloc(GetProcessHeap(),0,
            (cbChunk + 2) * sizeof(WCHAR));
  if (pWide == NULL) {
    PioTaskError(&c->lError,ERROR_NOT_ENOUGH_MEMORY);
    return;
  }

  if (!PioConvertChunkToWide(c,iTask,pWide,cbChunk + 2,&cchWide,&dwError)) {
    HeapFree(GetProcessHeap(),0,pWide);
    PioTaskError(&c->lError,dwError);
    return;
  }

  cbGot = WideCharToMultiByte(c->cpDest,0,pWide,cchWide,
            c->pszDest + c->pOffsets[iTask],(int)cbOut,NULL,NULL);
  HeapFree(GetProcessHeap(),0,pWide);
  if (cbGot <= 0 || (SIZE_T)cbGot != cbOut) {
    PioTaskError(&c->lError,(cbGot <= 0) ? ERROR_NO_UNICODE_TRANSLATION
                                         : ERROR_INVALID_DATA);
  }
}

static BOOL PioConvertTextSerial(const char *pszData, SIZE_T cbData,
                                 UINT cpSource, UINT cpDest,
                                 char **ppszText, DWORD *pcbText,
                                 DWORD *pdwError)
{
  WCHAR *pWide;
  char *pszOut;
  int cchWide;
  int cbOut;
  int cbCheck;

  if (cbData > (SIZE_T)INT_MAX - 2 ||
      cbData > (((SIZE_T)-1) / sizeof(WCHAR)) - 2) {
    PioSetError(pdwError,ERROR_FILE_TOO_LARGE);
    return FALSE;
  }

  pWide = (WCHAR *)HeapAlloc(GetProcessHeap(),0,
            (cbData + 2) * sizeof(WCHAR));
  if (pWide == NULL) {
    PioSetError(pdwError,ERROR_NOT_ENOUGH_MEMORY);
    return FALSE;
  }

  cchWide = MultiByteToWideChar(cpSource,0,pszData,(int)cbData,
              pWide,(int)(cbData + 2));
  if (cchWide <= 0) {
    DWORD dwError = GetLastError();
    HeapFree(GetProcessHeap(),0,pWide);
    if (dwError == 0)
      dwError = ERROR_NO_UNICODE_TRANSLATION;
    PioSetError(pdwError,dwError);
    return FALSE;
  }

  cbOut = WideCharToMultiByte(cpDest,0,pWide,cchWide,NULL,0,NULL,NULL);
  if (cbOut <= 0) {
    HeapFree(GetProcessHeap(),0,pWide);
    PioSetError(pdwError,ERROR_NO_UNICODE_TRANSLATION);
    return FALSE;
  }

  if (!PioAllocText((SIZE_T)cbOut,&pszOut,NULL,pdwError)) {
    HeapFree(GetProcessHeap(),0,pWide);
    return FALSE;
  }

  cbCheck = WideCharToMultiByte(cpDest,0,pWide,cchWide,pszOut,cbOut,NULL,NULL);
  HeapFree(GetProcessHeap(),0,pWide);

  if (cbCheck != cbOut) {
    GlobalFree(pszOut);
    PioSetError(pdwError,ERROR_NO_UNICODE_TRANSLATION);
    return FALSE;
  }

  if (ppszText != NULL)
    *ppszText = pszOut;
  else
    GlobalFree(pszOut);
  if (pcbText != NULL)
    *pcbText = (DWORD)cbOut;
  return TRUE;
}

BOOL PIO_ConvertText(const char *pszData, SIZE_T cbData,
                     UINT cpSource, UINT cpDest,
                     char **ppszText, DWORD *pcbText, DWORD *pdwError)
{
  CPINFO cpi;
  UINT uSrc = cpSource;
  UINT uDst = cpDest;
  BOOL bSerial = FALSE;
  BOOL bSrcUtf8;
  BOOL bSrcDbcs = FALSE;
  PIOSEGMENTS seg;
  PIOCONVERTCTX ctx;
  SIZE_T *pOffsets = NULL;
  SIZE_T *pSizes = NULL;
  char *pszOut = NULL;
  UINT i;
  BOOL bOk = FALSE;

  if (ppszText != NULL)
    *ppszText = NULL;
  if (pcbText != NULL)
    *pcbText = 0;
  PioSetError(pdwError,0);

  if (uSrc == CP_ACP)
    uSrc = (UINT)GetACP();
  else if (uSrc == CP_OEMCP)
    uSrc = (UINT)GetOEMCP();
  if (uDst == CP_ACP)
    uDst = (UINT)GetACP();
  else if (uDst == CP_OEMCP)
    uDst = (UINT)GetOEMCP();

  if (uSrc == uDst)
    return PIO_CopyText((const BYTE *)pszData,cbData,ppszText,pcbText,pdwError);

  if (cbData == 0)
    return TRUE;

  bSrcUtf8 = (uSrc == CP_UTF8);
  if (bSrcUtf8) {
    // UTF-8 is stateless; segments are split at character starts.
  }
  else if (PioCodePageIsStateful(uSrc) || !GetCPInfo(uSrc,&cpi) ||
           cpi.MaxCharSize > 2) {
    bSerial = TRUE;
  }
  else
    bSrcDbcs = (cpi.MaxCharSize == 2);

  if (!bSerial) {
    if (PioCodePageIsStateful(uDst))
      bSerial = TRUE;
    else if (uDst != CP_UTF8 &&
             (!GetCPInfo(uDst,&cpi) || cpi.MaxCharSize > 2))
      bSerial = TRUE;
  }

  if (bSerial)
    return PioConvertTextSerial(pszData,cbData,uSrc,uDst,
             ppszText,pcbText,pdwError);

  ZeroMemory(&seg,sizeof(seg));
  if (bSrcUtf8) {
    if (!PioSegments_Build(pszData,cbData,TRUE,FALSE,&seg,pdwError))
      return FALSE;
  }
  else if (bSrcDbcs) {
    if (!PioSegments_BuildDbcs(pszData,cbData,uSrc,TRUE,&seg,pdwError))
      return FALSE;
  }
  else {
    if (!PioSegments_Build(pszData,cbData,FALSE,FALSE,&seg,pdwError))
      return FALSE;
  }

  pOffsets = (SIZE_T *)HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,
               seg.cTasks * sizeof(SIZE_T));
  pSizes = (SIZE_T *)HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,
             seg.cTasks * sizeof(SIZE_T));
  if (pOffsets == NULL || pSizes == NULL) {
    PioSetError(pdwError,ERROR_NOT_ENOUGH_MEMORY);
    goto cleanup;
  }

  ZeroMemory(&ctx,sizeof(ctx));
  ctx.pszData = pszData;
  ctx.cpSource = uSrc;
  ctx.cpDest = uDst;
  ctx.pStarts = seg.pStarts;
  ctx.pLengths = seg.pLengths;
  ctx.pOffsets = pOffsets;
  ctx.pSizes = pSizes;

  WorkerParallel_For(seg.cTasks,PioConvertSizeTask,&ctx);
  if (ctx.lError != 0) {
    PioSetError(pdwError,(DWORD)ctx.lError);
    goto cleanup;
  }

  {
    SIZE_T cbTotal = 0;
    for (i = 0; i < seg.cTasks; i++) {
      pOffsets[i] = cbTotal;
      if (PioAddOverflow(cbTotal,pSizes[i],&cbTotal)) {
        PioSetError(pdwError,ERROR_FILE_TOO_LARGE);
        goto cleanup;
      }
    }
    if (!PioAllocText(cbTotal,&pszOut,pcbText,pdwError))
      goto cleanup;
  }
  ctx.pszDest = pszOut;

  WorkerParallel_For(seg.cTasks,PioConvertTask,&ctx);
  if (ctx.lError != 0) {
    PioSetError(pdwError,(DWORD)ctx.lError);
    goto cleanup;
  }

  if (ppszText != NULL)
    *ppszText = pszOut;
  else
    GlobalFree(pszOut);
  pszOut = NULL;
  bOk = TRUE;

cleanup:
  if (!bOk) {
    if (pszOut != NULL)
      GlobalFree(pszOut);
    if (ppszText != NULL)
      *ppszText = NULL;
    if (pcbText != NULL)
      *pcbText = 0;
  }
  PioSegments_Clear(&seg);
  if (pOffsets != NULL)
    HeapFree(GetProcessHeap(),0,pOffsets);
  if (pSizes != NULL)
    HeapFree(GetProcessHeap(),0,pSizes);
  return bOk;
}


//=============================================================================
//
//  Writer
//
typedef enum
{
  PIO_WRITE_RAW = 0,
  PIO_WRITE_UTF16,
  PIO_WRITE_CODEPAGE

} PIOWRITEKIND;

typedef struct tagPIOWRITER
{
  HANDLE hFile;
  const char *pszText;
  SIZE_T cbText;
  PIOWRITEKIND kind;
  BOOL bReverse;
  BOOL bBOM;
  UINT uCodePage;
  BOOL bNoBestFit;
  BOOL bAllowDataLoss;
  DWORD dwCpFlags;
  const BYTE *pbPrefix;
  SIZE_T cbPrefix;

  PIOSEGMENTS seg;
  SIZE_T *pOffsets;
  SIZE_T *pSizes;

  BYTE *pbView;
  SIZE_T cbView;
  BOOL bMapped;

  LONG volatile lError;
  LONG volatile lDataLoss;

} PIOWRITER, *LPPIOWRITER;

static BOOL PioWriter_AllocArrays(LPPIOWRITER w, UINT cTasks, DWORD *pdwError)
{
  SIZE_T count = (cTasks != 0) ? cTasks : 1;

  w->pOffsets = (SIZE_T *)HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,
                   count * sizeof(SIZE_T));
  w->pSizes = (SIZE_T *)HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,
                 count * sizeof(SIZE_T));
  if (w->pOffsets == NULL || w->pSizes == NULL) {
    PioSetError(pdwError,ERROR_NOT_ENOUGH_MEMORY);
    return FALSE;
  }
  return TRUE;
}

static BOOL PioWriter_Begin(LPPIOWRITER w, SIZE_T cbTotal, DWORD *pdwError)
{
  LARGE_INTEGER liSize;

  if ((ULONGLONG)cbTotal > (ULONGLONG)0x7FFFFFFFFFFFFFFFULL) {
    PioSetError(pdwError,ERROR_FILE_TOO_LARGE);
    return FALSE;
  }

  liSize.QuadPart = (LONGLONG)cbTotal;
  if (!SetFilePointerEx(w->hFile,liSize,NULL,FILE_BEGIN)) {
    PioSetError(pdwError,GetLastError());
    return FALSE;
  }
  if (!SetEndOfFile(w->hFile)) {
    PioSetError(pdwError,GetLastError());
    return FALSE;
  }

  w->bMapped = FALSE;
  w->pbView = NULL;
  w->cbView = cbTotal;
  if (cbTotal == 0)
    return TRUE;

  {
    HANDLE hMapping = CreateFileMappingW(w->hFile,NULL,PAGE_READWRITE,
                        (DWORD)(((ULONGLONG)cbTotal) >> 32),
                        (DWORD)(cbTotal & 0xFFFFFFFF),
                        NULL);
    if (hMapping != NULL) {
      void *pvView = MapViewOfFile(hMapping,FILE_MAP_WRITE,0,0,0);
      CloseHandle(hMapping);
      if (pvView != NULL) {
        w->bMapped = TRUE;
        w->pbView = (BYTE *)pvView;
        return TRUE;
      }
    }
  }

  // Mapping is unavailable (some network or device file systems). The file
  // is already sized; the task loop falls back to sequential chunk writes.
  w->bMapped = FALSE;
  return TRUE;
}

static BOOL PioWriter_WritePrefix(LPPIOWRITER w, DWORD *pdwError)
{
  if (w->cbPrefix == 0)
    return TRUE;

  if (w->bMapped) {
    memcpy(w->pbView,w->pbPrefix,w->cbPrefix);
    return TRUE;
  }

  if (w->cbPrefix > (SIZE_T)MAXDWORD) {
    PioSetError(pdwError,ERROR_FILE_TOO_LARGE);
    return FALSE;
  }

  {
    LARGE_INTEGER liZero;
    DWORD dwWritten = 0;
    liZero.QuadPart = 0;
    if (!SetFilePointerEx(w->hFile,liZero,NULL,FILE_BEGIN)) {
      PioSetError(pdwError,GetLastError());
      return FALSE;
    }
    if (!WriteFile(w->hFile,w->pbPrefix,(DWORD)w->cbPrefix,&dwWritten,NULL)) {
      PioSetError(pdwError,GetLastError());
      return FALSE;
    }
    if ((SIZE_T)dwWritten != w->cbPrefix) {
      PioSetError(pdwError,ERROR_WRITE_FAULT);
      return FALSE;
    }
  }
  return TRUE;
}

static BOOL PioWriter_WriteFallback(LPPIOWRITER w, SIZE_T offset,
                                    const void *pbData, SIZE_T cbData,
                                    DWORD *pdwError)
{
  LARGE_INTEGER liOffset;
  DWORD dwWritten = 0;

  if (cbData == 0)
    return TRUE;
  if (cbData > (SIZE_T)MAXDWORD) {
    PioSetError(pdwError,ERROR_FILE_TOO_LARGE);
    return FALSE;
  }

  liOffset.QuadPart = (LONGLONG)offset;
  if (!SetFilePointerEx(w->hFile,liOffset,NULL,FILE_BEGIN)) {
    PioSetError(pdwError,GetLastError());
    return FALSE;
  }
  if (!WriteFile(w->hFile,pbData,(DWORD)cbData,&dwWritten,NULL)) {
    PioSetError(pdwError,GetLastError());
    return FALSE;
  }
  if ((SIZE_T)dwWritten != cbData) {
    PioSetError(pdwError,ERROR_WRITE_FAULT);
    return FALSE;
  }
  return TRUE;
}

static BOOL PioWriter_Finish(LPPIOWRITER w, DWORD *pdwError)
{
  if (!w->bMapped)
    return TRUE;

  {
    BOOL bOk = FlushViewOfFile(w->pbView,w->cbView) != 0;
    DWORD dwError = bOk ? 0 : GetLastError();
    BOOL bUnmapped = UnmapViewOfFile(w->pbView) != 0;
    DWORD dwUnmapError = bUnmapped ? 0 : GetLastError();

    w->pbView = NULL;
    w->bMapped = FALSE;

    if (!bOk) {
      PioSetError(pdwError,dwError);
      return FALSE;
    }
    if (!bUnmapped) {
      PioSetError(pdwError,dwUnmapError);
      return FALSE;
    }
  }
  return TRUE;
}

static void PioWriter_Cleanup(LPPIOWRITER w)
{
  if (w->bMapped && w->pbView != NULL) {
    UnmapViewOfFile(w->pbView);
    w->pbView = NULL;
    w->bMapped = FALSE;
  }
  if (w->pOffsets != NULL)
    HeapFree(GetProcessHeap(),0,w->pOffsets);
  if (w->pSizes != NULL)
    HeapFree(GetProcessHeap(),0,w->pSizes);
  PioSegments_Clear(&w->seg);
}

static void PioWriter_RunParallel(LPPIOWRITER w, WORKERPARALLELPROC pfnTask)
{
  if (w->seg.cTasks == 0)
    return;

  WorkerParallel_For(w->seg.cTasks,pfnTask,w);
}

// Positioned WriteFile fallback shares one file pointer, so tasks must run one
// at a time when the output cannot be mapped.
static void PioWriter_RunWrite(LPPIOWRITER w, WORKERPARALLELPROC pfnTask)
{
  if (w->seg.cTasks == 0)
    return;

  if (w->bMapped)
    WorkerParallel_For(w->seg.cTasks,pfnTask,w);
  else {
    UINT i;
    for (i = 0; i < w->seg.cTasks; i++)
      pfnTask(w,i);
  }
}

static void PioWriteRawTask(void *pvContext, UINT iTask)
{
  LPPIOWRITER w = (LPPIOWRITER)pvContext;
  SIZE_T start = w->seg.pStarts[iTask];
  SIZE_T length = w->seg.pLengths[iTask];
  DWORD dwError = 0;

  if (InterlockedCompareExchange(&w->lError,0,0) != 0)
    return;

  if (w->bMapped)
    memcpy(w->pbView + w->pOffsets[iTask],w->pszText + start,length);
  else if (!PioWriter_WriteFallback(w,w->pOffsets[iTask],w->pszText + start,
                                    length,&dwError))
    PioTaskError(&w->lError,dwError);
}

static void PioWriteUtf16SizeTask(void *pvContext, UINT iTask)
{
  LPPIOWRITER w = (LPPIOWRITER)pvContext;
  SIZE_T cbChunk = w->seg.pLengths[iTask];
  const char *pSrc = w->pszText + w->seg.pStarts[iTask];
  int cchWide;

  if (InterlockedCompareExchange(&w->lError,0,0) != 0)
    return;

  if (cbChunk > (SIZE_T)INT_MAX) {
    PioTaskError(&w->lError,ERROR_FILE_TOO_LARGE);
    return;
  }

  cchWide = MultiByteToWideChar(CP_UTF8,0,pSrc,(int)cbChunk,NULL,0);
  if (cchWide <= 0) {
    PioTaskError(&w->lError,ERROR_NO_UNICODE_TRANSLATION);
    return;
  }
  if ((SIZE_T)cchWide > ((SIZE_T)-1) / sizeof(WCHAR)) {
    PioTaskError(&w->lError,ERROR_FILE_TOO_LARGE);
    return;
  }
  w->pSizes[iTask] = (SIZE_T)cchWide * sizeof(WCHAR);
}

static void PioWriteUtf16Task(void *pvContext, UINT iTask)
{
  LPPIOWRITER w = (LPPIOWRITER)pvContext;
  SIZE_T cbChunk = w->seg.pLengths[iTask];
  SIZE_T cbOut = w->pSizes[iTask];
  SIZE_T cchWide = cbOut / sizeof(WCHAR);
  const char *pSrc = w->pszText + w->seg.pStarts[iTask];
  BYTE *pTemp = NULL;
  BYTE *pDest;
  DWORD dwError = 0;
  int cchGot;
  BOOL bOk = TRUE;

  if (InterlockedCompareExchange(&w->lError,0,0) != 0)
    return;

  if (cbChunk > (SIZE_T)INT_MAX || cchWide > (SIZE_T)INT_MAX) {
    PioTaskError(&w->lError,ERROR_FILE_TOO_LARGE);
    return;
  }

  if (w->bMapped)
    pDest = w->pbView + w->pOffsets[iTask];
  else {
    if (cbOut > 0) {
      pTemp = (BYTE *)HeapAlloc(GetProcessHeap(),0,cbOut);
      if (pTemp == NULL) {
        PioTaskError(&w->lError,ERROR_NOT_ENOUGH_MEMORY);
        return;
      }
    }
    pDest = pTemp;
  }

  cchGot = MultiByteToWideChar(CP_UTF8,0,pSrc,(int)cbChunk,
             (LPWSTR)pDest,(int)cchWide);
  if (cchGot <= 0 || (SIZE_T)cchGot != cchWide) {
    dwError = (cchGot <= 0) ? GetLastError() : ERROR_INVALID_DATA;
    if (dwError == 0)
      dwError = ERROR_NO_UNICODE_TRANSLATION;
    bOk = FALSE;
  }

  if (bOk && w->bReverse) {
    SIZE_T k;
    for (k = 0; k + 1 < cbOut; k += 2) {
      BYTE t = pDest[k];
      pDest[k] = pDest[k + 1];
      pDest[k + 1] = t;
    }
  }

  if (bOk && !w->bMapped)
    bOk = PioWriter_WriteFallback(w,w->pOffsets[iTask],pDest,cbOut,&dwError);

  if (pTemp != NULL)
    HeapFree(GetProcessHeap(),0,pTemp);

  if (!bOk)
    PioTaskError(&w->lError,dwError);
}

static void PioWriteCodepageSizeTask(void *pvContext, UINT iTask)
{
  LPPIOWRITER w = (LPPIOWRITER)pvContext;
  SIZE_T cbChunk = w->seg.pLengths[iTask];
  const char *pSrc = w->pszText + w->seg.pStarts[iTask];
  WCHAR *pWide = NULL;
  char *pScratch = NULL;
  int cchWide;
  int cbOut = 0;
  BOOL bUsedDefault = FALSE;
  DWORD dwError = 0;

  if (InterlockedCompareExchange(&w->lError,0,0) != 0)
    return;

  if (cbChunk > (SIZE_T)INT_MAX - 2) {
    PioTaskError(&w->lError,ERROR_FILE_TOO_LARGE);
    return;
  }

  pWide = (WCHAR *)HeapAlloc(GetProcessHeap(),0,
            (cbChunk + 2) * sizeof(WCHAR));
  if (pWide == NULL) {
    PioTaskError(&w->lError,ERROR_NOT_ENOUGH_MEMORY);
    return;
  }

  cchWide = MultiByteToWideChar(CP_UTF8,0,pSrc,(int)cbChunk,
              pWide,(int)(cbChunk + 2));
  if (cchWide <= 0) {
    dwError = GetLastError();
    if (dwError == 0)
      dwError = ERROR_NO_UNICODE_TRANSLATION;
    goto failed;
  }

  if (w->bNoBestFit) {
    SIZE_T cbCap;
    if ((SIZE_T)cchWide > (((SIZE_T)-1) - 16) / 2) {
      dwError = ERROR_FILE_TOO_LARGE;
      goto failed;
    }
    cbCap = (SIZE_T)cchWide * 2 + 16;
    if (cbCap > (SIZE_T)INT_MAX) {
      dwError = ERROR_FILE_TOO_LARGE;
      goto failed;
    }
    pScratch = (char *)HeapAlloc(GetProcessHeap(),0,cbCap);
    if (pScratch == NULL) {
      dwError = ERROR_NOT_ENOUGH_MEMORY;
      goto failed;
    }
    cbOut = WideCharToMultiByte(w->uCodePage,WC_NO_BEST_FIT_CHARS,
              pWide,cchWide,pScratch,(int)cbCap,NULL,&bUsedDefault);
    if (cbOut <= 0) {
      dwError = GetLastError();
      if (dwError == 0)
        dwError = ERROR_NO_UNICODE_TRANSLATION;
      goto failed;
    }
    if (bUsedDefault)
      InterlockedExchange(&w->lDataLoss,1);
  }
  else {
    int cbNeed = WideCharToMultiByte(w->uCodePage,0,pWide,cchWide,
                   NULL,0,NULL,NULL);
    if (cbNeed <= 0) {
      dwError = GetLastError();
      if (dwError == 0)
        dwError = ERROR_NO_UNICODE_TRANSLATION;
      goto failed;
    }
    cbOut = cbNeed;
  }

  w->pSizes[iTask] = (SIZE_T)cbOut;

failed:
  if (pScratch != NULL)
    HeapFree(GetProcessHeap(),0,pScratch);
  if (pWide != NULL)
    HeapFree(GetProcessHeap(),0,pWide);
  if (dwError != 0)
    PioTaskError(&w->lError,dwError);
}

static void PioWriteCodepageTask(void *pvContext, UINT iTask)
{
  LPPIOWRITER w = (LPPIOWRITER)pvContext;
  SIZE_T cbChunk = w->seg.pLengths[iTask];
  SIZE_T cbOut = w->pSizes[iTask];
  const char *pSrc = w->pszText + w->seg.pStarts[iTask];
  WCHAR *pWide = NULL;
  BYTE *pTemp = NULL;
  BYTE *pDest;
  DWORD dwError = 0;
  int cchWide;
  int cbGot;
  BOOL bOk = TRUE;

  if (InterlockedCompareExchange(&w->lError,0,0) != 0)
    return;

  if (cbChunk > (SIZE_T)INT_MAX - 2 || cbOut > (SIZE_T)INT_MAX) {
    PioTaskError(&w->lError,ERROR_FILE_TOO_LARGE);
    return;
  }

  if (w->bMapped)
    pDest = w->pbView + w->pOffsets[iTask];
  else {
    if (cbOut > 0) {
      pTemp = (BYTE *)HeapAlloc(GetProcessHeap(),0,cbOut);
      if (pTemp == NULL) {
        PioTaskError(&w->lError,ERROR_NOT_ENOUGH_MEMORY);
        return;
      }
    }
    pDest = pTemp;
  }

  pWide = (WCHAR *)HeapAlloc(GetProcessHeap(),0,
            (cbChunk + 2) * sizeof(WCHAR));
  if (pWide == NULL) {
    dwError = ERROR_NOT_ENOUGH_MEMORY;
    bOk = FALSE;
  }
  else {
    cchWide = MultiByteToWideChar(CP_UTF8,0,pSrc,(int)cbChunk,
                pWide,(int)(cbChunk + 2));
    if (cchWide <= 0) {
      dwError = GetLastError();
      if (dwError == 0)
        dwError = ERROR_NO_UNICODE_TRANSLATION;
      bOk = FALSE;
    }
    else {
      cbGot = WideCharToMultiByte(w->uCodePage,w->dwCpFlags,
                pWide,cchWide,(LPSTR)pDest,(int)cbOut,NULL,NULL);
      if (cbGot <= 0 || (SIZE_T)cbGot != cbOut) {
        dwError = (cbGot <= 0) ? GetLastError() : ERROR_INVALID_DATA;
        if (dwError == 0)
          dwError = ERROR_NO_UNICODE_TRANSLATION;
        bOk = FALSE;
      }
    }
    HeapFree(GetProcessHeap(),0,pWide);
  }

  if (bOk && !w->bMapped)
    bOk = PioWriter_WriteFallback(w,w->pOffsets[iTask],pDest,cbOut,&dwError);

  if (pTemp != NULL)
    HeapFree(GetProcessHeap(),0,pTemp);

  if (!bOk)
    PioTaskError(&w->lError,dwError);
}

// Builds absolute output offsets after the sizing pass. Returns FALSE on
// overflow.
static BOOL PioWriter_Layout(LPPIOWRITER w, SIZE_T cbPrefix, SIZE_T *pcbTotal,
                             DWORD *pdwError)
{
  SIZE_T total = cbPrefix;
  UINT i;

  for (i = 0; i < w->seg.cTasks; i++) {
    w->pOffsets[i] = total;
    if (PioAddOverflow(total,w->pSizes[i],&total)) {
      PioSetError(pdwError,ERROR_FILE_TOO_LARGE);
      return FALSE;
    }
  }
  *pcbTotal = total;
  return TRUE;
}

BOOL PIO_WriteRaw(HANDLE hFile, const char *pszData, SIZE_T cbData,
                  const BYTE *pbPrefix, SIZE_T cbPrefix, DWORD *pdwError)
{
  PIOWRITER w;
  SIZE_T cbTotal;
  BOOL bOk = FALSE;
  UINT i;

  PioSetError(pdwError,0);
  ZeroMemory(&w,sizeof(w));
  w.hFile = hFile;
  w.pszText = pszData;
  w.cbText = cbData;
  w.kind = PIO_WRITE_RAW;
  w.pbPrefix = pbPrefix;
  w.cbPrefix = cbPrefix;
  w.bMapped = FALSE;

  if (!PioSegments_Build(pszData,cbData,FALSE,FALSE,&w.seg,pdwError))
    return FALSE;

  if (!PioWriter_AllocArrays(&w,w.seg.cTasks,pdwError))
    goto cleanup;

  for (i = 0; i < w.seg.cTasks; i++)
    w.pSizes[i] = w.seg.pLengths[i];

  if (!PioWriter_Layout(&w,cbPrefix,&cbTotal,pdwError))
    goto cleanup;
  if (!PioWriter_Begin(&w,cbTotal,pdwError))
    goto cleanup;
  if (!PioWriter_WritePrefix(&w,pdwError))
    goto cleanup;

  PioWriter_RunWrite(&w,PioWriteRawTask);
  if (w.lError != 0) {
    PioSetError(pdwError,(DWORD)w.lError);
    goto cleanup;
  }
  if (!PioWriter_Finish(&w,pdwError))
    goto cleanup;

  bOk = TRUE;

cleanup:
  PioWriter_Cleanup(&w);
  return bOk;
}

BOOL PIO_WriteUtf16(HANDLE hFile, const char *pszText, SIZE_T cbText,
                    BOOL bReverse, BOOL bBOM, DWORD *pdwError)
{
  static const BYTE bomLE[2] = { 0xFF, 0xFE };
  static const BYTE bomBE[2] = { 0xFE, 0xFF };
  PIOWRITER w;
  SIZE_T cbTotal;
  BOOL bOk = FALSE;

  PioSetError(pdwError,0);
  ZeroMemory(&w,sizeof(w));
  w.hFile = hFile;
  w.pszText = pszText;
  w.cbText = cbText;
  w.kind = PIO_WRITE_UTF16;
  w.bReverse = bReverse;
  w.bBOM = bBOM;
  w.pbPrefix = bBOM ? (bReverse ? bomBE : bomLE) : NULL;
  w.cbPrefix = bBOM ? 2 : 0;
  w.bMapped = FALSE;

  if (!PioSegments_Build(pszText,cbText,TRUE,FALSE,&w.seg,pdwError))
    return FALSE;

  if (!PioWriter_AllocArrays(&w,w.seg.cTasks,pdwError))
    goto cleanup;

  PioWriter_RunParallel(&w,PioWriteUtf16SizeTask);
  if (w.lError != 0) {
    PioSetError(pdwError,(DWORD)w.lError);
    goto cleanup;
  }

  if (!PioWriter_Layout(&w,w.cbPrefix,&cbTotal,pdwError))
    goto cleanup;
  if (!PioWriter_Begin(&w,cbTotal,pdwError))
    goto cleanup;
  if (!PioWriter_WritePrefix(&w,pdwError))
    goto cleanup;

  PioWriter_RunWrite(&w,PioWriteUtf16Task);
  if (w.lError != 0) {
    PioSetError(pdwError,(DWORD)w.lError);
    goto cleanup;
  }
  if (!PioWriter_Finish(&w,pdwError))
    goto cleanup;

  bOk = TRUE;

cleanup:
  PioWriter_Cleanup(&w);
  return bOk;
}

BOOL PIO_WriteCodepage(HANDLE hFile, const char *pszText, SIZE_T cbText,
                       UINT uCodePage, BOOL bAllowDataLoss, BOOL *pbDataLoss,
                       DWORD *pdwError)
{
  PIOWRITER w;
  SIZE_T cbTotal;
  BOOL bOk = FALSE;
  BOOL bWhole;

  if (pbDataLoss != NULL)
    *pbDataLoss = FALSE;
  PioSetError(pdwError,0);

  ZeroMemory(&w,sizeof(w));
  w.hFile = hFile;
  w.pszText = pszText;
  w.cbText = cbText;
  w.kind = PIO_WRITE_CODEPAGE;
  w.uCodePage = uCodePage;
  w.bNoBestFit = (!PioCodePageIsStateful(uCodePage) && uCodePage != 54936);
  w.bAllowDataLoss = bAllowDataLoss;
  w.bMapped = FALSE;

  bWhole = PioCodePageIsStateful(uCodePage);
  if (!PioSegments_Build(pszText,cbText,TRUE,bWhole,&w.seg,pdwError))
    return FALSE;

  if (!PioWriter_AllocArrays(&w,w.seg.cTasks,pdwError))
    goto cleanup;

  PioWriter_RunParallel(&w,PioWriteCodepageSizeTask);
  if (w.lError != 0) {
    PioSetError(pdwError,(DWORD)w.lError);
    goto cleanup;
  }

  if (w.lDataLoss && !bAllowDataLoss) {
    if (pbDataLoss != NULL)
      *pbDataLoss = TRUE;
    bOk = FALSE;
    goto cleanup;
  }

  w.dwCpFlags = (w.bNoBestFit && w.lDataLoss) ? WC_NO_BEST_FIT_CHARS : 0;

  if (!PioWriter_Layout(&w,0,&cbTotal,pdwError))
    goto cleanup;
  if (!PioWriter_Begin(&w,cbTotal,pdwError))
    goto cleanup;

  PioWriter_RunWrite(&w,PioWriteCodepageTask);
  if (w.lError != 0) {
    PioSetError(pdwError,(DWORD)w.lError);
    goto cleanup;
  }
  if (!PioWriter_Finish(&w,pdwError))
    goto cleanup;

  bOk = TRUE;

cleanup:
  PioWriter_Cleanup(&w);
  return bOk;
}
