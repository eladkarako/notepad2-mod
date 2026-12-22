/******************************************************************************
*
* Notepad2-mod
*
* MenuIcons.c
*   Opt-in Fluent UI System Icons for menus
*
*   The masks are stored in the embedded IDR_MENUICONS RCDATA resource (built
*   by resources/tools/menu-icons.py). Bitmaps are created on demand as 32bpp
*   premultiplied DIB sections, tinted from the current system colours, with a
*   semi-transparent sunken treatment and cached per icon, size and state.
*
* See README.md for more information about this source code.
* See LICENSE for details about distribution and modification.
*
******************************************************************************/

#include <windows.h>
#include <math.h>
#include "MenuIcons.h"
#include "resource.h"

extern HINSTANCE g_hInstance;

#define COUNTOF(ar) (sizeof(ar)/sizeof((ar)[0]))

#define MENUICON_MAGIC         0x494D504EUL  // "NPMI"
#define MENUICON_VERSION       1
#define MENUICON_HEADER_SIZE   16
#define MENUICON_MAX_SIZES     16
#define MENUICON_MAX_SIZE      128
#define MENUICON_STATE_NORMAL  0
#define MENUICON_STATE_CHECKED 1
#define MENUICON_STATE_RADIO   2
#define MENUICON_GLYPH_ALPHA   170
#define MENUICON_SHADOW_ALPHA  85
#define MENUICON_LIGHT_ALPHA   230
#define MENUICON_BADGE_ALPHA   235

typedef struct tagMENUICONBITMAP
{
  DWORD   dwIcon;
  int     iSize;
  int     iState;
  HBITMAP hbmp;
} MENUICONBITMAP;

typedef struct tagMENUICONPALETTE
{
  COLORREF crMenu;
  COLORREF crText;
  COLORREF crHighlight;
  COLORREF crHighlightText;
  COLORREF crShadow;
  COLORREF crLight;
} MENUICONPALETTE;

typedef struct tagMENUPOPUPCOMMAND
{
  LPCWSTR pszText;
  UINT    uId;
} MENUPOPUPCOMMAND;


// Menu items that open a submenu have no command id in the menu resource, so
// they are matched by their resource label. The ids only identify the icon.
static const MENUPOPUPCOMMAND g_PopupCommands[] = {
  { L"&Reload",               IDM_FILE_RELOAD_MENU },
  { L"&Launch",               IDM_FILE_LAUNCH_MENU },
  { L"&Encoding",             IDM_ENCODING_MENU },
  { L"Line Endin&gs",         IDM_LINEENDINGS_MENU },
  { L"&Favorites",            IDM_FILE_FAVORITES_MENU },
  { L"L&ines",                IDM_EDIT_LINES_MENU },
  { L"&Block",                IDM_EDIT_BLOCK_MENU },
  { L"&Enclose Selection",    IDM_EDIT_ENCLOSE_MENU },
  { L"C&onvert",              IDM_EDIT_CONVERT_MENU },
  { L"I&nsert",               IDM_EDIT_INSERT_MENU },
  { L"Spec&ial",              IDM_EDIT_SPECIAL_MENU },
  { L"Bookmarks",             IDM_EDIT_BOOKMARKS_MENU },
  { L"Mar&k Occurrences",     IDM_VIEW_MARKOCCURRENCES_MENU },
  { L"Window Title Displa&y", IDM_VIEW_TITLEDISPLAY_MENU },
  { L"Esc &Key Function",     IDM_VIEW_ESCFUNCTION_MENU },
};

static BOOL             g_bEnabled = FALSE;
static int              g_iDpiScalePercent = 100;
static const BYTE      *g_pData = NULL;
static DWORD            g_cbData = 0;
static WORD             g_wSizeCount = 0;
static WORD             g_wSizes[MENUICON_MAX_SIZES];
static DWORD            g_dwIconCount = 0;
static DWORD            g_dwCommandCount = 0;
static DWORD            g_dwCommandsOffset = 0;
static DWORD            g_dwEntriesOffset = 0;
static int              g_iIconSize = 0;
static MENUICONPALETTE  g_Palette;
static MENUICONBITMAP  *g_pCache = NULL;
static int              g_cCache = 0;
static int              g_cCacheAlloc = 0;


static WORD ReadU16(const BYTE *p)
{
  return (WORD)((WORD)p[0] | ((WORD)p[1] << 8));
}

static DWORD ReadU32(const BYTE *p)
{
  return (DWORD)p[0] |
         ((DWORD)p[1] << 8) |
         ((DWORD)p[2] << 16) |
         ((DWORD)p[3] << 24);
}

static BYTE BlendChannel(BYTE a,BYTE b,int weight)
{
  return (BYTE)(((int)a * (255 - weight) + (int)b * weight + 127) / 255);
}

static COLORREF MixColor(COLORREF crBase,COLORREF crTarget,int weight)
{
  return RGB(BlendChannel(GetRValue(crBase),GetRValue(crTarget),weight),
             BlendChannel(GetGValue(crBase),GetGValue(crTarget),weight),
             BlendChannel(GetBValue(crBase),GetBValue(crTarget),weight));
}

static void GetPalette(MENUICONPALETTE *pPalette)
{
  pPalette->crMenu = GetSysColor(COLOR_MENU);
  pPalette->crText = GetSysColor(COLOR_MENUTEXT);
  pPalette->crHighlight = GetSysColor(COLOR_HIGHLIGHT);
  pPalette->crHighlightText = GetSysColor(COLOR_HIGHLIGHTTEXT);
  pPalette->crShadow = MixColor(pPalette->crMenu,RGB(0,0,0),120);
  pPalette->crLight = MixColor(pPalette->crMenu,RGB(255,255,255),230);
}

static BOOL PaletteEquals(const MENUICONPALETTE *pA,const MENUICONPALETTE *pB)
{
  return pA->crMenu == pB->crMenu &&
         pA->crText == pB->crText &&
         pA->crHighlight == pB->crHighlight &&
         pA->crHighlightText == pB->crHighlightText &&
         pA->crShadow == pB->crShadow &&
         pA->crLight == pB->crLight;
}

static UINT GetWindowDpi(HWND hwnd)
{
  typedef UINT (WINAPI *PFN_GETDPIFORWINDOW)(HWND);
  static PFN_GETDPIFORWINDOW pfnGetDpiForWindow = NULL;
  static BOOL bResolved = FALSE;

  if (!bResolved) {
    bResolved = TRUE;
    pfnGetDpiForWindow = (PFN_GETDPIFORWINDOW)(void *)GetProcAddress(
      GetModuleHandleW(L"user32.dll"),"GetDpiForWindow");
  }

  if (pfnGetDpiForWindow && hwnd) {
    UINT dpi = pfnGetDpiForWindow(hwnd);
    if (dpi != 0)
      return dpi;
  }

  {
    HDC hdc = GetDC(NULL);
    if (hdc) {
      int dpi = GetDeviceCaps(hdc,LOGPIXELSX);
      ReleaseDC(NULL,hdc);
      if (dpi > 0)
        return (UINT)dpi;
    }
  }
  return 96;
}

static BOOL LoadIconResource(void)
{
  HRSRC hRsrc;
  HGLOBAL hMem;
  const BYTE *pData;
  DWORD cbData;
  DWORD dwHeaderEnd;
  DWORD dwIconCount;
  DWORD dwCommandCount;
  DWORD dwCommandsOffset;
  DWORD dwEntriesOffset;
  WORD wVersion;
  WORD wSizeCount;
  WORD wSizes[MENUICON_MAX_SIZES];
  WORD i;

  if (g_pData)
    return TRUE;

  hRsrc = FindResourceW(g_hInstance,MAKEINTRESOURCEW(IDR_MENUICONS),RT_RCDATA);
  if (!hRsrc)
    return FALSE;

  cbData = SizeofResource(g_hInstance,hRsrc);
  if (cbData < MENUICON_HEADER_SIZE)
    return FALSE;

  hMem = LoadResource(g_hInstance,hRsrc);
  if (!hMem)
    return FALSE;

  pData = (const BYTE *)LockResource(hMem);
  if (!pData)
    return FALSE;

  if (ReadU32(pData) != MENUICON_MAGIC)
    return FALSE;

  wVersion = ReadU16(pData + 4);
  wSizeCount = ReadU16(pData + 6);
  if (wVersion != MENUICON_VERSION || wSizeCount == 0 || wSizeCount > MENUICON_MAX_SIZES)
    return FALSE;

  dwHeaderEnd = MENUICON_HEADER_SIZE + (DWORD)wSizeCount * 2;
  if (dwHeaderEnd > cbData)
    return FALSE;

  dwIconCount = ReadU32(pData + 8);
  dwCommandCount = ReadU32(pData + 12);
  if (dwIconCount == 0 || dwCommandCount == 0)
    return FALSE;

  if (dwCommandCount > (cbData - dwHeaderEnd) / 8)
    return FALSE;

  dwCommandsOffset = dwHeaderEnd;
  dwEntriesOffset = dwCommandsOffset + dwCommandCount * 8;
  if (dwEntriesOffset > cbData)
    return FALSE;

  if (dwIconCount > (cbData - dwEntriesOffset) / (12 * (DWORD)wSizeCount))
    return FALSE;

  for (i = 0; i < wSizeCount; i++) {
    WORD wSize = ReadU16(pData + MENUICON_HEADER_SIZE + (DWORD)i * 2);
    if (wSize == 0 || wSize > MENUICON_MAX_SIZE)
      return FALSE;
    wSizes[i] = wSize;
  }

  for (i = 0; i < wSizeCount; i++)
    g_wSizes[i] = wSizes[i];
  g_dwIconCount = dwIconCount;
  g_dwCommandCount = dwCommandCount;
  g_dwCommandsOffset = dwCommandsOffset;
  g_dwEntriesOffset = dwEntriesOffset;
  g_wSizeCount = wSizeCount;
  g_pData = pData;
  g_cbData = cbData;
  return TRUE;
}

static BOOL FindIconIndex(DWORD dwCommand,WORD *pwIconIndex)
{
  DWORD dwLow = 0;
  DWORD dwHigh = g_dwCommandCount;

  while (dwLow < dwHigh) {
    DWORD dwMid = dwLow + (dwHigh - dwLow) / 2;
    const BYTE *pEntry = g_pData + g_dwCommandsOffset + dwMid * 8;
    DWORD dwId = ReadU32(pEntry);

    if (dwId == dwCommand) {
      WORD wIcon = ReadU16(pEntry + 4);
      if (wIcon >= g_dwIconCount)
        return FALSE;
      *pwIconIndex = wIcon;
      return TRUE;
    }
    if (dwId < dwCommand)
      dwLow = dwMid + 1;
    else
      dwHigh = dwMid;
  }
  return FALSE;
}

static UINT ResolvePopupCommand(HMENU hMenu,int iItem)
{
  WCHAR tch[128];
  size_t i;

  if (GetMenuStringW(hMenu,(UINT)iItem,tch,COUNTOF(tch),MF_BYPOSITION) == 0)
    return 0;

  for (i = 0; i < COUNTOF(g_PopupCommands); i++) {
    if (lstrcmpW(tch,g_PopupCommands[i].pszText) == 0)
      return g_PopupCommands[i].uId;
  }
  return 0;
}

static BOOL UnpackMask(const BYTE *pSrc,DWORD cbSrc,BYTE *pDst,DWORD cbDst)
{
  DWORD iSrc = 0;
  DWORD iDst = 0;

  while (iSrc < cbSrc && iDst < cbDst) {
    signed char ctrl = (signed char)pSrc[iSrc++];
    if (ctrl >= 0) {
      DWORD cbCopy = (DWORD)ctrl + 1;
      if (cbCopy > cbSrc - iSrc || cbCopy > cbDst - iDst)
        return FALSE;
      CopyMemory(pDst + iDst,pSrc + iSrc,cbCopy);
      iSrc += cbCopy;
      iDst += cbCopy;
    }
    else if (ctrl != -128) {
      DWORD cbRun = (DWORD)(1 - (int)ctrl);
      if (iSrc >= cbSrc || cbRun > cbDst - iDst)
        return FALSE;
      FillMemory(pDst + iDst,cbRun,pSrc[iSrc++]);
      iDst += cbRun;
    }
  }
  return iDst == cbDst;
}

static BOOL GetMaskEntry(WORD wIconIndex,int iTargetSize,int *piSourceSize,
                         const BYTE **ppData,DWORD *pcbData)
{
  int iBest = -1;
  int iBestDiff = 0;
  WORD i;

  for (i = 0; i < g_wSizeCount; i++) {
    int iDiff = (int)g_wSizes[i] - iTargetSize;
    if (iDiff < 0)
      iDiff = -iDiff;
    if (iBest < 0 || iDiff < iBestDiff ||
        (iDiff == iBestDiff && g_wSizes[i] > g_wSizes[iBest])) {
      iBest = (int)i;
      iBestDiff = iDiff;
    }
  }
  if (iBest < 0)
    return FALSE;

  {
    const BYTE *pEntry = g_pData + g_dwEntriesOffset +
      ((DWORD)wIconIndex * g_wSizeCount + (DWORD)iBest) * 12;
    DWORD dwOffset = ReadU32(pEntry);
    DWORD cbLength = ReadU32(pEntry + 4);
    DWORD cbRaw = ReadU32(pEntry + 8);
    DWORD cbExpected = (DWORD)g_wSizes[iBest] * g_wSizes[iBest];

    if (cbRaw != cbExpected || dwOffset > g_cbData || cbLength > g_cbData - dwOffset)
      return FALSE;

    *piSourceSize = (int)g_wSizes[iBest];
    *ppData = g_pData + dwOffset;
    *pcbData = cbLength;
    return TRUE;
  }
}

static void ScaleMask(const BYTE *pSrc,int iSrcSize,BYTE *pDst,int iDstSize)
{
  int x,y;

  for (y = 0; y < iDstSize; y++) {
    double fy = ((double)y + 0.5) * iSrcSize / iDstSize - 0.5;
    int y0,y1;
    double wy;

    if (fy <= 0.0) {
      y0 = y1 = 0;
      wy = 0.0;
    }
    else if (fy >= iSrcSize - 1) {
      y0 = y1 = iSrcSize - 1;
      wy = 0.0;
    }
    else {
      y0 = (int)fy;
      y1 = y0 + 1;
      wy = fy - y0;
    }

    for (x = 0; x < iDstSize; x++) {
      double fx = ((double)x + 0.5) * iSrcSize / iDstSize - 0.5;
      int x0,x1;
      double wx;
      double top,bottom,value;

      if (fx <= 0.0) {
        x0 = x1 = 0;
        wx = 0.0;
      }
      else if (fx >= iSrcSize - 1) {
        x0 = x1 = iSrcSize - 1;
        wx = 0.0;
      }
      else {
        x0 = (int)fx;
        x1 = x0 + 1;
        wx = fx - x0;
      }

      top = pSrc[y0 * iSrcSize + x0] * (1.0 - wx) + pSrc[y0 * iSrcSize + x1] * wx;
      bottom = pSrc[y1 * iSrcSize + x0] * (1.0 - wx) + pSrc[y1 * iSrcSize + x1] * wx;
      value = top * (1.0 - wy) + bottom * wy;
      if (value < 0.0)
        value = 0.0;
      else if (value > 255.0)
        value = 255.0;
      pDst[y * iDstSize + x] = (BYTE)(value + 0.5);
    }
  }
}

static BYTE *DecodeMask(WORD wIconIndex,int iTargetSize)
{
  int iSourceSize = 0;
  const BYTE *pData = NULL;
  DWORD cbData = 0;
  int iDstCount;
  BYTE *pMask;
  BYTE *pSource;

  if (!GetMaskEntry(wIconIndex,iTargetSize,&iSourceSize,&pData,&cbData))
    return NULL;

  iDstCount = iTargetSize * iTargetSize;
  pMask = (BYTE *)HeapAlloc(GetProcessHeap(),0,(SIZE_T)iDstCount);
  if (!pMask)
    return NULL;

  if (iSourceSize == iTargetSize) {
    if (!UnpackMask(pData,cbData,pMask,(DWORD)iDstCount)) {
      HeapFree(GetProcessHeap(),0,pMask);
      return NULL;
    }
    return pMask;
  }

  pSource = (BYTE *)HeapAlloc(GetProcessHeap(),0,(SIZE_T)iSourceSize * iSourceSize);
  if (!pSource) {
    HeapFree(GetProcessHeap(),0,pMask);
    return NULL;
  }

  if (!UnpackMask(pData,cbData,pSource,(DWORD)(iSourceSize * iSourceSize))) {
    HeapFree(GetProcessHeap(),0,pSource);
    HeapFree(GetProcessHeap(),0,pMask);
    return NULL;
  }

  ScaleMask(pSource,iSourceSize,pMask,iTargetSize);
  HeapFree(GetProcessHeap(),0,pSource);
  return pMask;
}

static void CompositeLayer(int *pR,int *pG,int *pB,int *pA,COLORREF cr, int iAlpha)
{
  int iInv;

  if (iAlpha <= 0)
    return;
  if (iAlpha > 255)
    iAlpha = 255;

  iInv = 255 - iAlpha;
  *pR = (GetRValue(cr) * iAlpha + *pR * iInv + 127) / 255;
  *pG = (GetGValue(cr) * iAlpha + *pG * iInv + 127) / 255;
  *pB = (GetBValue(cr) * iAlpha + *pB * iInv + 127) / 255;
  *pA = (255 * iAlpha + *pA * iInv + 127) / 255;
}

static int ScaleAlpha(int iMask,int iOpacity)
{
  return (iMask * iOpacity + 127) / 255;
}

static double DistanceToSegment(double px,double py,double ax,double ay,double bx,double by)
{
  double dx = bx - ax;
  double dy = by - ay;
  double len2 = dx * dx + dy * dy;
  double t = 0.0;
  double qx,qy;

  if (len2 > 0.0)
    t = ((px - ax) * dx + (py - ay) * dy) / len2;
  if (t < 0.0)
    t = 0.0;
  else if (t > 1.0)
    t = 1.0;

  qx = ax + t * dx - px;
  qy = ay + t * dy - py;
  return sqrt(qx * qx + qy * qy);
}

static int Coverage(double dValue)
{
  if (dValue <= 0.0)
    return 0;
  if (dValue >= 1.0)
    return 255;
  return (int)(dValue * 255.0 + 0.5);
}

static void CompositeBadge(BYTE *pBits,int iSize,int iState,const MENUICONPALETTE *pPalette)
{
  double r = iSize * 0.22;
  double cx;
  double cy;
  int x,y;

  if (r < 3.15)
    r = 3.15;
  cx = iSize - r - 0.75;
  cy = cx;

  for (y = 0; y < iSize; y++) {
    for (x = 0; x < iSize; x++) {
      double px = x + 0.5;
      double py = y + 0.5;
      double dx = px - cx;
      double dy = py - cy;
      double dist = sqrt(dx * dx + dy * dy);
      int iCover = Coverage(r + 0.5 - dist);
      int idx = y * iSize + x;
      int iR,iG,iB,iA;
      BYTE *pixel;

      if (iCover <= 0)
        continue;

      pixel = pBits + idx * 4;
      iR = pixel[2];
      iG = pixel[1];
      iB = pixel[0];
      iA = pixel[3];

      CompositeLayer(&iR,&iG,&iB,&iA,
                     pPalette->crHighlight,ScaleAlpha(iCover,MENUICON_BADGE_ALPHA));

      if (iState == MENUICON_STATE_CHECKED) {
        double hw = iSize * 0.045;
        double d1,d2;
        int iStroke;
        if (hw < 0.65)
          hw = 0.65;
        d1 = DistanceToSegment(px,py,
                               cx - 0.43 * r,cy + 0.02 * r,
                               cx - 0.09 * r,cy + 0.36 * r);
        d2 = DistanceToSegment(px,py,
                               cx - 0.09 * r,cy + 0.36 * r,
                               cx + 0.46 * r,cy - 0.34 * r);
        iStroke = Coverage(0.5 + hw - (d1 < d2 ? d1 : d2));
        if (iStroke > 0)
          CompositeLayer(&iR,&iG,&iB,&iA,
                         pPalette->crHighlightText,iStroke);
      }
      else if (iState == MENUICON_STATE_RADIO) {
        int iDot = Coverage(r * 0.38 + 0.5 - dist);
        if (iDot > 0)
          CompositeLayer(&iR,&iG,&iB,&iA,
                         pPalette->crHighlightText,iDot);
      }

      pixel[0] = (BYTE)iB;
      pixel[1] = (BYTE)iG;
      pixel[2] = (BYTE)iR;
      pixel[3] = (BYTE)iA;
    }
  }
}

static HBITMAP CreateIconBitmap(WORD wIconIndex,int iTargetSize,int iState)
{
  BYTE *pMask;
  BITMAPINFO bmi;
  void *pvBits = NULL;
  HBITMAP hbmp;
  int offset;
  int x,y;

  pMask = DecodeMask(wIconIndex,iTargetSize);
  if (!pMask)
    return NULL;

  ZeroMemory(&bmi,sizeof(bmi));
  bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
  bmi.bmiHeader.biWidth = iTargetSize;
  bmi.bmiHeader.biHeight = -iTargetSize;
  bmi.bmiHeader.biPlanes = 1;
  bmi.bmiHeader.biBitCount = 32;
  bmi.bmiHeader.biCompression = BI_RGB;

  hbmp = CreateDIBSection(NULL,&bmi,DIB_RGB_COLORS,&pvBits,NULL,0);
  if (!hbmp) {
    HeapFree(GetProcessHeap(),0,pMask);
    return NULL;
  }

  offset = (iTargetSize + 8) / 16;
  if (offset < 1)
    offset = 1;
  else if (offset > 3)
    offset = 3;

  for (y = 0; y < iTargetSize; y++) {
    for (x = 0; x < iTargetSize; x++) {
      int idx = y * iTargetSize + x;
      int r = 0,g = 0,b = 0,a = 0;
      int iShadow = 0;
      int iLight = 0;
      int iGlyph = pMask[idx];
      BYTE *px = (BYTE *)pvBits + idx * 4;

      if (x + offset < iTargetSize && y + offset < iTargetSize)
        iShadow = pMask[(y + offset) * iTargetSize + (x + offset)];
      if (x >= offset && y >= offset)
        iLight = pMask[(y - offset) * iTargetSize + (x - offset)];

      CompositeLayer(&r,&g,&b,&a,g_Palette.crShadow,
                     ScaleAlpha(iShadow,MENUICON_SHADOW_ALPHA));
      CompositeLayer(&r,&g,&b,&a,g_Palette.crLight,
                     ScaleAlpha(iLight,MENUICON_LIGHT_ALPHA));
      CompositeLayer(&r,&g,&b,&a,g_Palette.crText,
                     ScaleAlpha(iGlyph,MENUICON_GLYPH_ALPHA));

      px[0] = (BYTE)b;
      px[1] = (BYTE)g;
      px[2] = (BYTE)r;
      px[3] = (BYTE)a;
    }
  }

  if (iState != MENUICON_STATE_NORMAL)
    CompositeBadge((BYTE *)pvBits,iTargetSize,iState,&g_Palette);

  HeapFree(GetProcessHeap(),0,pMask);
  return hbmp;
}

static HBITMAP GetCachedBitmap(WORD wIconIndex,int iSize,int iState)
{
  int i;
  HBITMAP hbmp;
  MENUICONBITMAP *pNew;

  for (i = 0; i < g_cCache; i++) {
    if (g_pCache[i].dwIcon == (DWORD)wIconIndex &&
        g_pCache[i].iSize == iSize &&
        g_pCache[i].iState == iState)
      return g_pCache[i].hbmp;
  }

  if (g_cCache == g_cCacheAlloc) {
    int cNew = g_cCacheAlloc ? g_cCacheAlloc * 2 : 64;
    if (g_pCache)
      pNew = (MENUICONBITMAP *)HeapReAlloc(GetProcessHeap(),0,g_pCache,
                                           (SIZE_T)cNew * sizeof(MENUICONBITMAP));
    else
      pNew = (MENUICONBITMAP *)HeapAlloc(GetProcessHeap(),0,
                                         (SIZE_T)cNew * sizeof(MENUICONBITMAP));
    if (!pNew)
      return NULL;
    g_pCache = pNew;
    g_cCacheAlloc = cNew;
  }

  hbmp = CreateIconBitmap(wIconIndex,iSize,iState);
  if (!hbmp)
    return NULL;

  g_pCache[g_cCache].dwIcon = (DWORD)wIconIndex;
  g_pCache[g_cCache].iSize = iSize;
  g_pCache[g_cCache].iState = iState;
  g_pCache[g_cCache].hbmp = hbmp;
  g_cCache++;
  return hbmp;
}

static void DeleteCache(void)
{
  int i;
  for (i = 0; i < g_cCache; i++)
    DeleteObject(g_pCache[i].hbmp);
  if (g_pCache)
    HeapFree(GetProcessHeap(),0,g_pCache);
  g_pCache = NULL;
  g_cCache = 0;
  g_cCacheAlloc = 0;
}

static void ClearMenuIcons(HMENU hMenu)
{
  int i;
  int cItems;

  if (!hMenu)
    return;
  cItems = GetMenuItemCount(hMenu);
  if (cItems <= 0)
    return;

  for (i = 0; i < cItems; i++) {
    MENUITEMINFOW mii;
    ZeroMemory(&mii,sizeof(mii));
    mii.cbSize = sizeof(mii);
    mii.fMask = MIIM_SUBMENU;
    if (GetMenuItemInfoW(hMenu,(UINT)i,TRUE,&mii) && mii.hSubMenu)
      ClearMenuIcons(mii.hSubMenu);

    ZeroMemory(&mii,sizeof(mii));
    mii.cbSize = sizeof(mii);
    mii.fMask = MIIM_BITMAP;
    mii.hbmpItem = NULL;
    SetMenuItemInfoW(hMenu,(UINT)i,TRUE,&mii);
  }
}

static void ApplyMenuRecursive(HMENU hMenu,int iSize)
{
  int i;
  int cItems = GetMenuItemCount(hMenu);

  for (i = 0; i < cItems; i++) {
    MENUITEMINFOW mii;
    DWORD dwCommand;
    WORD wIconIndex;
    HBITMAP hbmp;
    int iState = MENUICON_STATE_NORMAL;

    ZeroMemory(&mii,sizeof(mii));
    mii.cbSize = sizeof(mii);
    mii.fMask = MIIM_FTYPE | MIIM_ID | MIIM_STATE | MIIM_SUBMENU | MIIM_BITMAP;
    if (!GetMenuItemInfoW(hMenu,(UINT)i,TRUE,&mii))
      continue;
    if (mii.fType & MFT_SEPARATOR)
      continue;

    dwCommand = mii.wID;
    if (mii.hSubMenu) {
      UINT uPopupId = ResolvePopupCommand(hMenu,i);
      if (uPopupId != 0)
        dwCommand = uPopupId;
    }

    if (dwCommand != 0 && FindIconIndex(dwCommand,&wIconIndex)) {
      if (mii.fState & MF_CHECKED)
        iState = (mii.fType & MFT_RADIOCHECK) ? MENUICON_STATE_RADIO : MENUICON_STATE_CHECKED;

      hbmp = GetCachedBitmap(wIconIndex,iSize,iState);
      if (hbmp && hbmp != mii.hbmpItem) {
        MENUITEMINFOW set;
        ZeroMemory(&set,sizeof(set));
        set.cbSize = sizeof(set);
        set.fMask = MIIM_BITMAP;
        set.hbmpItem = hbmp;
        SetMenuItemInfoW(hMenu,(UINT)i,TRUE,&set);
      }
    }

    if (mii.hSubMenu)
      ApplyMenuRecursive(mii.hSubMenu,iSize);
  }
}


//=============================================================================
//
//  MenuIcons_SetDpiScale()
//
void MenuIcons_SetDpiScale(int iPercent)
{
  if (iPercent < 50)
    iPercent = 50;
  else if (iPercent > 300)
    iPercent = 300;

  if (g_iDpiScalePercent != iPercent) {
    g_iDpiScalePercent = iPercent;
    g_iIconSize = 0;
  }
}


//=============================================================================
//
//  MenuIcons_SetEnabled()
//
void MenuIcons_SetEnabled(HWND hwndOwner,BOOL bEnable)
{
  g_bEnabled = bEnable ? TRUE : FALSE;

  if (!g_bEnabled) {
    if (hwndOwner)
      ClearMenuIcons(GetMenu(hwndOwner));
    DeleteCache();
    g_iIconSize = 0;
  }
}


//=============================================================================
//
//  MenuIcons_ApplyMenu()
//
void MenuIcons_ApplyMenu(HWND hwndOwner,HMENU hMenu)
{
  MENUICONPALETTE palette;
  UINT dpi;
  int iSize;

  if (!g_bEnabled || !hMenu)
    return;
  if (!LoadIconResource())
    return;

  dpi = GetWindowDpi(hwndOwner);
  if (g_iDpiScalePercent != 100)
    dpi = (UINT)MulDiv((int)dpi,g_iDpiScalePercent,100);
  iSize = MulDiv(16,(int)dpi,96);
  if (iSize < 8)
    iSize = 8;
  else if (iSize > MENUICON_MAX_SIZE)
    iSize = MENUICON_MAX_SIZE;

  GetPalette(&palette);
  if (g_iIconSize != iSize || !PaletteEquals(&palette,&g_Palette)) {
    HMENU hMain = hwndOwner ? GetMenu(hwndOwner) : NULL;
    ClearMenuIcons(hMain);
    if (hMenu != hMain)
      ClearMenuIcons(hMenu);
    DeleteCache();
    g_iIconSize = iSize;
    g_Palette = palette;
    ApplyMenuRecursive(hMain,iSize);
  }

  ApplyMenuRecursive(hMenu,iSize);
}


//=============================================================================
//
//  MenuIcons_NotifyThemeChanged()
//
void MenuIcons_NotifyThemeChanged(HWND hwndOwner)
{
  if (g_pCache || g_cCache) {
    if (hwndOwner)
      ClearMenuIcons(GetMenu(hwndOwner));
    DeleteCache();
  }
  g_iIconSize = 0;
}


//=============================================================================
//
//  MenuIcons_Cleanup()
//
void MenuIcons_Cleanup(HWND hwndOwner)
{
  g_bEnabled = FALSE;
  if (hwndOwner)
    ClearMenuIcons(GetMenu(hwndOwner));
  DeleteCache();
  g_iIconSize = 0;
  g_pData = NULL;
  g_cbData = 0;
  g_dwIconCount = 0;
  g_dwCommandCount = 0;
  g_wSizeCount = 0;
}
