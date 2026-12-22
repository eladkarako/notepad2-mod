/******************************************************************************
*
* Notepad2-mod
*
* MenuScroll.c
*   Opt-in scrolling for long native menus
*
*   Windows draws scroll arrows on a native popup menu when its content is
*   taller than MENUINFO.cyMax. The cap is the smaller of 75% of the monitor
*   work area, and the space below the menu bar item for a main-menu popup,
*   with a small floor so the popup stays usable when the window is near the
*   bottom of the screen. Short menus keep their natural height and show no
*   scroll arrows.
*
* See README.md for more information about this source code.
* See LICENSE for details about distribution and modification.
*
******************************************************************************/

#include <windows.h>
#include "MenuScroll.h"

#define MENUSCROLL_MAX_PERCENT  75
#define MENUSCROLL_MIN_HEIGHT   120

static BOOL g_bEnabled = FALSE;
static int  g_iDpiScalePercent = 100;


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

static BOOL GetMainPopupAnchor(HWND hwndOwner,HMENU hMenu,POINT *ppt)
{
  HMENU hMain;
  int cItems;
  int i;

  if (!hwndOwner || !hMenu)
    return FALSE;

  hMain = GetMenu(hwndOwner);
  if (!hMain || hMain == hMenu)
    return FALSE;

  cItems = GetMenuItemCount(hMain);
  for (i = 0; i < cItems; i++) {
    MENUITEMINFOW mii;
    RECT rc;

    ZeroMemory(&mii,sizeof(mii));
    mii.cbSize = sizeof(mii);
    mii.fMask = MIIM_SUBMENU;
    if (GetMenuItemInfoW(hMain,(UINT)i,TRUE,&mii) && mii.hSubMenu == hMenu) {
      if (GetMenuItemRect(hwndOwner,hMain,(UINT)i,&rc)) {
        ppt->x = rc.left;
        ppt->y = rc.bottom;
        return TRUE;
      }
      break;
    }
  }
  return FALSE;
}

static int GetMenuMaxHeight(HWND hwndOwner,HMENU hMenu)
{
  HMONITOR hMonitor;
  MONITORINFO monitorInfo;
  POINT ptAnchor;
  int iWorkHeight;
  int iMaxHeight;
  int iMinHeight;
  int dpi;

  hMonitor = MonitorFromWindow(hwndOwner ? hwndOwner : NULL,MONITOR_DEFAULTTONEAREST);
  ZeroMemory(&monitorInfo,sizeof(monitorInfo));
  monitorInfo.cbSize = sizeof(monitorInfo);
  if (!GetMonitorInfoW(hMonitor,&monitorInfo))
    return 0;

  iWorkHeight = (int)(monitorInfo.rcWork.bottom - monitorInfo.rcWork.top);
  if (iWorkHeight <= 0)
    return 0;

  iMaxHeight = MulDiv(iWorkHeight,MENUSCROLL_MAX_PERCENT,100);
  if (iMaxHeight < 1)
    iMaxHeight = 1;

  dpi = (int)GetWindowDpi(hwndOwner);
  if (g_iDpiScalePercent != 100)
    dpi = MulDiv(dpi,g_iDpiScalePercent,100);
  iMinHeight = MulDiv(MENUSCROLL_MIN_HEIGHT,dpi,96);
  if (iMinHeight > iMaxHeight)
    iMinHeight = iMaxHeight;

  if (GetMainPopupAnchor(hwndOwner,hMenu,&ptAnchor)) {
    int iAvailable = (int)(monitorInfo.rcWork.bottom - ptAnchor.y);
    if (iAvailable < iMaxHeight)
      iMaxHeight = iAvailable;
    if (iMaxHeight < iMinHeight)
      iMaxHeight = iMinHeight;
  }

  return iMaxHeight;
}

static void ApplyMenuRecursive(HWND hwndOwner,HMENU hMenu)
{
  int cItems;
  int i;
  int iMaxHeight;

  if (!hMenu)
    return;

  iMaxHeight = GetMenuMaxHeight(hwndOwner,hMenu);
  if (iMaxHeight > 0) {
    MENUINFO mi;
    ZeroMemory(&mi,sizeof(mi));
    mi.cbSize = sizeof(mi);
    mi.fMask = MIM_MAXHEIGHT;
    mi.cyMax = (UINT)iMaxHeight;
    SetMenuInfo(hMenu,&mi);
  }

  cItems = GetMenuItemCount(hMenu);
  for (i = 0; i < cItems; i++) {
    MENUITEMINFOW mii;
    ZeroMemory(&mii,sizeof(mii));
    mii.cbSize = sizeof(mii);
    mii.fMask = MIIM_SUBMENU;
    if (GetMenuItemInfoW(hMenu,(UINT)i,TRUE,&mii) && mii.hSubMenu)
      ApplyMenuRecursive(hwndOwner,mii.hSubMenu);
  }
}

static void ClearMenuRecursive(HMENU hMenu)
{
  int cItems;
  int i;

  if (!hMenu)
    return;

  {
    MENUINFO mi;
    ZeroMemory(&mi,sizeof(mi));
    mi.cbSize = sizeof(mi);
    mi.fMask = MIM_MAXHEIGHT;
    mi.cyMax = 0;
    SetMenuInfo(hMenu,&mi);
  }

  cItems = GetMenuItemCount(hMenu);
  for (i = 0; i < cItems; i++) {
    MENUITEMINFOW mii;
    ZeroMemory(&mii,sizeof(mii));
    mii.cbSize = sizeof(mii);
    mii.fMask = MIIM_SUBMENU;
    if (GetMenuItemInfoW(hMenu,(UINT)i,TRUE,&mii) && mii.hSubMenu)
      ClearMenuRecursive(mii.hSubMenu);
  }
}


//=============================================================================
//
//  MenuScroll_SetEnabled()
//
void MenuScroll_SetEnabled(HWND hwndOwner,BOOL bEnable)
{
  BOOL bWasEnabled = g_bEnabled;

  g_bEnabled = bEnable ? TRUE : FALSE;

  if (!g_bEnabled && bWasEnabled && hwndOwner)
    ClearMenuRecursive(GetMenu(hwndOwner));
}


//=============================================================================
//
//  MenuScroll_SetDpiScale()
//
void MenuScroll_SetDpiScale(int iPercent)
{
  if (iPercent < 50)
    iPercent = 50;
  else if (iPercent > 300)
    iPercent = 300;
  g_iDpiScalePercent = iPercent;
}


//=============================================================================
//
//  MenuScroll_ApplyMenu()
//
void MenuScroll_ApplyMenu(HWND hwndOwner,HMENU hMenu)
{
  if (!g_bEnabled || !hMenu)
    return;

  ApplyMenuRecursive(hwndOwner,hMenu);
}


//=============================================================================
//
//  MenuScroll_Cleanup()
//
void MenuScroll_Cleanup(HWND hwndOwner)
{
  if (hwndOwner && g_bEnabled)
    ClearMenuRecursive(GetMenu(hwndOwner));
  g_bEnabled = FALSE;
}
