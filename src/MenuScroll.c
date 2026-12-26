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
#define MENUSCROLL_WHEEL_DELTA  WHEEL_DELTA
#define MENUSCROLL_DEFAULT_LINES 3
#define MENUSCROLL_MAX_NOTCHES   20

#ifndef MN_GETHMENU
#define MN_GETHMENU     0x01E1
#endif
#ifndef MN_BUTTONDOWN
#define MN_BUTTONDOWN   0x01ED
#endif
#ifndef MN_BUTTONUP
#define MN_BUTTONUP     0x01EF
#endif
#define MENUSCROLL_ARROW_UP     0xFFFFFFFDU
#define MENUSCROLL_ARROW_DOWN   0xFFFFFFFCU

static BOOL  g_bEnabled = FALSE;
static int   g_iDpiScalePercent = 100;
static HWND  g_hwndOwner = NULL;
static HHOOK g_hMessageFilter = NULL;
static HHOOK g_hMouseHook = NULL;
static BOOL  g_bInWheelScroll = FALSE;
static HWND  g_hwndWheelMenu = NULL;
static int   g_iWheelDelta = 0;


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


static BOOL IsMenuWindow(HWND hwnd)
{
  WCHAR szClass[16];

  if (!hwnd || !IsWindow(hwnd))
    return FALSE;
  szClass[0] = L'\0';
  if (GetClassNameW(hwnd,szClass,sizeof(szClass)/sizeof(szClass[0])) == 0)
    return FALSE;
  return lstrcmpW(szClass,L"#32768") == 0;
}

static HWND FindMenuWindowAtPoint(POINT pt)
{
  HWND hwnd = WindowFromPoint(pt);
  DWORD threadId;

  if (!hwnd)
    return NULL;

  if (!IsMenuWindow(hwnd)) {
    hwnd = GetAncestor(hwnd,GA_ROOT);
    if (!IsMenuWindow(hwnd))
      return NULL;
  }

  // A low-level mouse hook is global. Only handle menus owned by this UI
  // thread so another application's popup menu is left alone.
  threadId = GetWindowThreadProcessId(hwnd,NULL);
  return (threadId == GetCurrentThreadId()) ? hwnd : NULL;
}

static BOOL MenuIsScrollable(HWND hwndMenu,HMENU hMenu)
{
  RECT rcMenu;
  int cItems;
  int i;
  BOOL bAbove = FALSE;
  BOOL bBelow = FALSE;

  if (!GetWindowRect(hwndMenu,&rcMenu))
    return FALSE;

  cItems = GetMenuItemCount(hMenu);
  if (cItems <= 1)
    return FALSE;

  for (i = 0; i < cItems; i++) {
    RECT rcItem;

    if (!g_hwndOwner ||
        !GetMenuItemRect(g_hwndOwner,hMenu,(UINT)i,&rcItem)) {
      if (!GetMenuItemRect(hwndMenu,hMenu,(UINT)i,&rcItem))
        continue;
    }
    if (rcItem.bottom <= rcItem.top)
      continue;
    if (rcItem.top < rcMenu.top)
      bAbove = TRUE;
    if (rcItem.bottom > rcMenu.bottom)
      bBelow = TRUE;
  }

  return bAbove || bBelow;
}

static UINT GetWheelScrollLines(void)
{
  UINT lines = MENUSCROLL_DEFAULT_LINES;

  if (!SystemParametersInfoW(SPI_GETWHEELSCROLLLINES,0,&lines,0))
    return MENUSCROLL_DEFAULT_LINES;
  if (lines == WHEEL_PAGESCROLL)
    return 5;
  if (lines > MENUSCROLL_MAX_NOTCHES)
    lines = MENUSCROLL_MAX_NOTCHES;
  return lines;
}

static BOOL HandleMenuWheel(HWND hwndMenu,int delta)
{
  HMENU hMenu = NULL;
  DWORD_PTR result = 0;
  int steps;
  int lines;
  int count;
  int i;
  UINT arrow;

  if (!SendMessageTimeoutW(hwndMenu,MN_GETHMENU,0,0,
        SMTO_ABORTIFHUNG,100,&result) || result == 0)
    return FALSE;

  hMenu = (HMENU)result;
  if (!MenuIsScrollable(hwndMenu,hMenu))
    return FALSE;

  if (g_hwndWheelMenu != hwndMenu) {
    g_hwndWheelMenu = hwndMenu;
    g_iWheelDelta = 0;
  }

  if (delta == 0)
    return TRUE;

  g_iWheelDelta += delta;
  if (g_iWheelDelta > -MENUSCROLL_WHEEL_DELTA &&
      g_iWheelDelta < MENUSCROLL_WHEEL_DELTA)
    return TRUE;

  lines = (int)GetWheelScrollLines();
  if (lines <= 0) {
    g_iWheelDelta = 0;
    return TRUE;
  }

  steps = g_iWheelDelta / MENUSCROLL_WHEEL_DELTA;
  g_iWheelDelta -= steps * MENUSCROLL_WHEEL_DELTA;
  if (steps > MENUSCROLL_MAX_NOTCHES)
    steps = MENUSCROLL_MAX_NOTCHES;
  else if (steps < -MENUSCROLL_MAX_NOTCHES)
    steps = -MENUSCROLL_MAX_NOTCHES;

  arrow = (steps > 0) ? MENUSCROLL_ARROW_UP : MENUSCROLL_ARROW_DOWN;
  count = ((steps < 0) ? -steps : steps) * lines;

  g_bInWheelScroll = TRUE;
  for (i = 0; i < count; i++) {
    SendMessageW(hwndMenu,MN_BUTTONDOWN,arrow,0);
    SendMessageW(hwndMenu,MN_BUTTONUP,arrow,0);
  }
  g_bInWheelScroll = FALSE;

  return TRUE;
}

static BOOL HandleMenuWheelAtPoint(POINT pt,int delta)
{
  HWND hwndMenu = FindMenuWindowAtPoint(pt);
  return hwndMenu && HandleMenuWheel(hwndMenu,delta);
}

static LRESULT CALLBACK MenuScroll_MessageHook(int nCode,WPARAM wParam,
                                               LPARAM lParam)
{
  if (nCode == MSGF_MENU && g_bEnabled && !g_bInWheelScroll) {
    const MSG *msg = (const MSG *)lParam;
    if (msg && msg->message == WM_MOUSEWHEEL) {
      POINT pt;

      pt.x = (int)(short)LOWORD(msg->lParam);
      pt.y = (int)(short)HIWORD(msg->lParam);
      if (HandleMenuWheelAtPoint(pt,GET_WHEEL_DELTA_WPARAM(msg->wParam)))
        return 1;
    }
  }

  return CallNextHookEx(g_hMessageFilter,nCode,wParam,lParam);
}

static LRESULT CALLBACK MenuScroll_MouseHook(int nCode,WPARAM wParam,
                                             LPARAM lParam)
{
  if (nCode == HC_ACTION && g_bEnabled && !g_bInWheelScroll &&
      wParam == WM_MOUSEWHEEL) {
    const MSLLHOOKSTRUCT *info = (const MSLLHOOKSTRUCT *)lParam;
    if (info &&
        HandleMenuWheelAtPoint(info->pt,
                               (int)(short)HIWORD(info->mouseData)))
      return 1;
  }

  return CallNextHookEx(g_hMouseHook,nCode,wParam,lParam);
}

static void InstallHooks(void)
{
  if (!g_hMessageFilter) {
    g_hMessageFilter = SetWindowsHookExW(WH_MSGFILTER,MenuScroll_MessageHook,
                                         NULL,GetCurrentThreadId());
  }
  if (!g_hMouseHook) {
    g_hMouseHook = SetWindowsHookExW(WH_MOUSE_LL,MenuScroll_MouseHook,
                                     GetModuleHandleW(NULL),0);
  }
}

static void UninstallHooks(void)
{
  if (g_hMouseHook) {
    UnhookWindowsHookEx(g_hMouseHook);
    g_hMouseHook = NULL;
  }
  if (g_hMessageFilter) {
    UnhookWindowsHookEx(g_hMessageFilter);
    g_hMessageFilter = NULL;
  }
  g_hwndWheelMenu = NULL;
  g_iWheelDelta = 0;
}


//=============================================================================
//
//  MenuScroll_SetEnabled()
//
void MenuScroll_SetEnabled(HWND hwndOwner,BOOL bEnable)
{
  BOOL bWasEnabled = g_bEnabled;

  g_bEnabled = bEnable ? TRUE : FALSE;
  if (hwndOwner)
    g_hwndOwner = hwndOwner;

  if (g_bEnabled) {
    InstallHooks();
  }
  else {
    UninstallHooks();
    if (bWasEnabled && hwndOwner)
      ClearMenuRecursive(GetMenu(hwndOwner));
  }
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
  g_hwndOwner = NULL;
  UninstallHooks();
}
