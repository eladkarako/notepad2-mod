/******************************************************************************
*
* Notepad2-mod
*
* BitmapScale.c
*   Nearest-neighbour bitmap scaling for program-wide DPI scaling
*
* See README.md for more information about this source code.
* See LICENSE for details about distribution and modification.
*
******************************************************************************/

#include <windows.h>
#include "BitmapScale.h"


//=============================================================================
//
//  BitmapScaleNearest()
//  Scale a bitmap to the requested size, preserving alpha for 32-bit sources.
//
HBITMAP BitmapScaleNearest(HBITMAP hbmpSrc,int cx,int cy)
{
  BITMAP bm;
  BITMAPINFO bmi;
  HDC hdc;
  BYTE *pSrc;
  void *pDstBits = NULL;
  HBITMAP hbmpDst = NULL;
  int x,y;

  if (!hbmpSrc || cx <= 0 || cy <= 0)
    return NULL;

  if (!GetObject(hbmpSrc,sizeof(bm),&bm))
    return NULL;
  if (bm.bmWidth <= 0 || bm.bmHeight <= 0)
    return NULL;

  hdc = GetDC(NULL);
  if (!hdc)
    return NULL;

  ZeroMemory(&bmi,sizeof(bmi));
  bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
  bmi.bmiHeader.biWidth = bm.bmWidth;
  bmi.bmiHeader.biHeight = -bm.bmHeight;
  bmi.bmiHeader.biPlanes = 1;
  bmi.bmiHeader.biBitCount = 32;
  bmi.bmiHeader.biCompression = BI_RGB;

  pSrc = LocalAlloc(LPTR,(size_t)bm.bmWidth * (size_t)bm.bmHeight * 4);
  if (pSrc && GetDIBits(hdc,hbmpSrc,0,(UINT)bm.bmHeight,pSrc,&bmi,DIB_RGB_COLORS) == bm.bmHeight) {
    BITMAPINFO bmiDst = bmi;
    bmiDst.bmiHeader.biWidth = cx;
    bmiDst.bmiHeader.biHeight = -cy;
    hbmpDst = CreateDIBSection(hdc,&bmiDst,DIB_RGB_COLORS,&pDstBits,NULL,0);
    if (hbmpDst && pDstBits) {
      for (y = 0; y < cy; y++) {
        int sy = (int)((size_t)y * (size_t)bm.bmHeight / (size_t)cy);
        for (x = 0; x < cx; x++) {
          int sx = (int)((size_t)x * (size_t)bm.bmWidth / (size_t)cx);
          const BYTE *src = pSrc + ((size_t)sy * (size_t)bm.bmWidth + (size_t)sx) * 4;
          BYTE *dst = (BYTE*)pDstBits + ((size_t)y * (size_t)cx + (size_t)x) * 4;
          dst[0] = src[0];
          dst[1] = src[1];
          dst[2] = src[2];
          dst[3] = (bm.bmBitsPixel == 32) ? src[3] : 0xFF;
        }
      }
    }
  }

  if (pSrc)
    LocalFree(pSrc);
  ReleaseDC(NULL,hdc);

  return hbmpDst;
}
