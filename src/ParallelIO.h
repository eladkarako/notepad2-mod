/******************************************************************************
*
* Notepad2-mod
*
* ParallelIO.h
*   Multipart file reader and writer
*
* See README.md for more information about this source code.
* See LICENSE for details about distribution and modification.
*
******************************************************************************/

#ifndef NOTEPAD2_PARALLELIO_H
#define NOTEPAD2_PARALLELIO_H

#include <windows.h>

// An opened input file. PIOInput_Open() opens the file and records its size
// with the long-path aware helper; PIOInput_Map() maps it read-only, or falls
// back to reading it into a heap buffer when mapping is unavailable. Both
// steps are separate so callers can refuse a large file before its pages are
// committed or its contents are copied.
typedef struct tagPIOINPUT
{
  HANDLE hFile;
  HANDLE hMapping;
  const BYTE *pbData;
  SIZE_T cbData;
  BYTE *pbOwned;       // fallback buffer when bMapped is FALSE
  BOOL   bMapped;

} PIOINPUT, *LPPIOINPUT;

BOOL PIOInput_Open(LPCWSTR pszFile, LPPIOINPUT pInput, DWORD *pdwError);
BOOL PIOInput_Map(LPPIOINPUT pInput, DWORD *pdwError);
void PIOInput_Close(LPPIOINPUT pInput);

// Reader conversions. The returned text is allocated with GlobalAlloc (and
// carries trailing zero padding) so EditFileData_Clear() can release it with
// GlobalFree(). cbData is limited to DWORD because EDITFILEDATA stores a DWORD.
BOOL PIO_CopyText(const BYTE *pbData, SIZE_T cbData,
                  char **ppszText, DWORD *pcbText, DWORD *pdwError);
BOOL PIO_Utf16ToUtf8(const BYTE *pbData, SIZE_T cbData,
                     BOOL bReverse, BOOL bSkipBOM,
                     char **ppszText, DWORD *pcbText, BOOL *pbUnicodeErr,
                     DWORD *pdwError);
BOOL PIO_CodepageToUtf8(const char *pszData, SIZE_T cbData, UINT uCodePage,
                        char **ppszText, DWORD *pcbText, DWORD *pdwError);
BOOL PIO_ConvertText(const char *pszData, SIZE_T cbData,
                     UINT cpSource, UINT cpDest,
                     char **ppszText, DWORD *pcbText, DWORD *pdwError);

// Writer conversions. They truncate/pre-allocate the file opened by the
// caller, write it through a memory-mapped view in parallel disjoint ranges,
// and flush the view before returning. If mapping is unavailable they fall
// back to sequential chunked WriteFile calls. hFile is never closed.
//
// PIO_WriteCodepage() checks for characters the code page cannot represent
// before touching the file. When such characters exist and bAllowDataLoss is
// FALSE it sets *pbDataLoss and returns FALSE without modifying the file.
BOOL PIO_WriteRaw(HANDLE hFile, const char *pszData, SIZE_T cbData,
                  const BYTE *pbPrefix, SIZE_T cbPrefix, DWORD *pdwError);
BOOL PIO_WriteUtf16(HANDLE hFile, const char *pszText, SIZE_T cbText,
                    BOOL bReverse, BOOL bBOM, DWORD *pdwError);
BOOL PIO_WriteCodepage(HANDLE hFile, const char *pszText, SIZE_T cbText,
                       UINT uCodePage, BOOL bAllowDataLoss, BOOL *pbDataLoss,
                       DWORD *pdwError);

#endif
