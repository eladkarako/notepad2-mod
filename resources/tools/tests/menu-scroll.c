// uses: MenuScroll.c
//
// Menu scrolling unit test.
//
// Verifies that MenuScroll leaves menus untouched while disabled, caps a
// normal popup at 75% of the monitor work area, lowers the cap to the space
// below the menu bar when the window is near the bottom of the screen, still
// applies the normal cap to submenus, and clears the cap when disabled or
// cleaned up.

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <wchar.h>

#include "MenuScroll.h"

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")

static int g_checks = 0;
static int g_failures = 0;

static BOOL Check(BOOL condition,const WCHAR *message)
{
  g_checks++;
  if (condition)
    return TRUE;

  g_failures++;
  wprintf(L"FAIL: %ls\n",message);
  return FALSE;
}

static UINT TestDpi(HWND hwnd)
{
  typedef UINT (WINAPI *PFN_GETDPIFORWINDOW)(HWND);
  PFN_GETDPIFORWINDOW pfnGetDpiForWindow =
    (PFN_GETDPIFORWINDOW)(void *)GetProcAddress(
      GetModuleHandleW(L"user32.dll"),"GetDpiForWindow");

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

static int QueryMaxHeight(HMENU menu)
{
  MENUINFO mi;
  ZeroMemory(&mi,sizeof(mi));
  mi.cbSize = sizeof(mi);
  mi.fMask = MIM_MAXHEIGHT;
  if (!GetMenuInfo(menu,&mi))
    return -1;
  return (int)mi.cyMax;
}

static int ClampInt(int value,int minimum,int maximum)
{
  if (value < minimum)
    return minimum;
  if (value > maximum)
    return maximum;
  return value;
}

static BOOL GetExpectedCaps(HWND hwnd,HMENU menubar,int *pMaxHeight,int *pMinHeight)
{
  HMONITOR hMonitor = MonitorFromWindow(hwnd,MONITOR_DEFAULTTONEAREST);
  MONITORINFO mi;
  int workHeight;

  ZeroMemory(&mi,sizeof(mi));
  mi.cbSize = sizeof(mi);
  if (!hMonitor || !GetMonitorInfoW(hMonitor,&mi))
    return FALSE;

  workHeight = (int)(mi.rcWork.bottom - mi.rcWork.top);
  if (workHeight <= 0)
    return FALSE;

  *pMaxHeight = MulDiv(workHeight,75,100);
  *pMinHeight = MulDiv(120,(int)TestDpi(hwnd),96);
  if (*pMinHeight > *pMaxHeight)
    *pMinHeight = *pMaxHeight;
  (void)menubar;
  return TRUE;
}

static LRESULT CALLBACK TestWndProc(HWND hwnd,UINT msg,WPARAM wParam,LPARAM lParam)
{
  return DefWindowProcW(hwnd,msg,wParam,lParam);
}

int wmain(void)
{
  HINSTANCE instance = GetModuleHandleW(NULL);
  WNDCLASSW wc;
  HWND hwnd;
  HMENU menubar,menu,submenu;
  HMONITOR hMonitor;
  MONITORINFO monitorInfo;
  RECT itemRect;
  int maxHeight = 0,minHeight = 0;
  int expected;

  ZeroMemory(&wc,sizeof(wc));
  wc.lpfnWndProc = TestWndProc;
  wc.hInstance = instance;
  wc.lpszClassName = L"Notepad2MenuScrollTest";
  RegisterClassW(&wc);

  hwnd = CreateWindowExW(0,wc.lpszClassName,L"MenuScrollTest",WS_OVERLAPPEDWINDOW,
                         40,40,400,300,NULL,NULL,instance,NULL);
  if (!hwnd) {
    wprintf(L"FAIL: could not create test window\n");
    return 1;
  }
  ShowWindow(hwnd,SW_SHOWNOACTIVATE);

  menubar = CreateMenu();
  menu = CreatePopupMenu();
  submenu = CreatePopupMenu();
  if (!menubar || !menu || !submenu) {
    wprintf(L"FAIL: could not create menus\n");
    DestroyWindow(hwnd);
    return 1;
  }

  AppendMenuW(menu,MF_STRING,20001,L"&First");
  AppendMenuW(menu,MF_STRING,20002,L"&Second");
  AppendMenuW(submenu,MF_STRING,20003,L"&Child");
  AppendMenuW(menu,MF_STRING|MF_POPUP,(UINT_PTR)submenu,L"&Sub");
  AppendMenuW(menubar,MF_STRING|MF_POPUP,(UINT_PTR)menu,L"&Test");
  SetMenu(hwnd,menubar);

  hMonitor = MonitorFromWindow(hwnd,MONITOR_DEFAULTTONEAREST);
  ZeroMemory(&monitorInfo,sizeof(monitorInfo));
  monitorInfo.cbSize = sizeof(monitorInfo);
  if (!GetMonitorInfoW(hMonitor,&monitorInfo)) {
    wprintf(L"FAIL: could not read monitor information\n");
    SetMenu(hwnd,NULL);
    DestroyMenu(menubar);
    DestroyWindow(hwnd);
    return 1;
  }

  Check(GetExpectedCaps(hwnd,menubar,&maxHeight,&minHeight),
        L"monitor work area is usable");

  // Disabled by default: applying must not set a maximum height.
  MenuScroll_ApplyMenu(hwnd,menu);
  Check(QueryMaxHeight(menu) == 0,L"menus stay uncapped while disabled");
  Check(QueryMaxHeight(submenu) == 0,L"submenus stay uncapped while disabled");

  // Near the top of the screen a normal popup is capped at 75% work area.
  MenuScroll_SetEnabled(hwnd,TRUE);
  SetWindowPos(hwnd,NULL,monitorInfo.rcWork.left + 40,monitorInfo.rcWork.top + 40,
               400,300,SWP_NOZORDER|SWP_NOACTIVATE);
  Check(GetMenuItemRect(hwnd,menubar,0,&itemRect) != FALSE,
        L"menu bar item rectangle is available");

  MenuScroll_ApplyMenu(hwnd,menu);
  expected = maxHeight;
  if (GetMenuItemRect(hwnd,menubar,0,&itemRect)) {
    int available = (int)(monitorInfo.rcWork.bottom - itemRect.bottom);
    expected = ClampInt(available,minHeight,maxHeight);
  }
  Check(QueryMaxHeight(menu) == expected,L"normal popup is capped at the expected height");
  Check(QueryMaxHeight(submenu) == maxHeight,L"submenu gets the normal 75% cap");

  // Near the bottom of the screen the cap shrinks to the remaining space
  // (with the usable floor), so Windows scrolls instead of cropping.
  SetWindowPos(hwnd,NULL,monitorInfo.rcWork.left + 40,monitorInfo.rcWork.bottom - 100,
               400,300,SWP_NOZORDER|SWP_NOACTIVATE);
  if (GetMenuItemRect(hwnd,menubar,0,&itemRect)) {
    int available = (int)(monitorInfo.rcWork.bottom - itemRect.bottom);
    expected = ClampInt(available,minHeight,maxHeight);
    MenuScroll_ApplyMenu(hwnd,menu);
    Check(QueryMaxHeight(menu) == expected,
          L"low window uses the remaining screen height as the cap");
    Check(QueryMaxHeight(menu) < maxHeight,
          L"low window produces a tighter cap than the normal 75% limit");
    Check(QueryMaxHeight(menu) >= minHeight,
          L"low window keeps at least the minimum usable height");
  }
  else {
    Check(FALSE,L"menu bar item rectangle is available near the bottom");
  }

  // Turning the option off clears the cap from the main menu and submenus.
  MenuScroll_SetEnabled(hwnd,FALSE);
  Check(QueryMaxHeight(menu) == 0,L"disabling clears the main popup cap");
  Check(QueryMaxHeight(submenu) == 0,L"disabling clears the submenu cap");

  // Cleanup also clears and can be followed by a fresh enable.
  MenuScroll_SetEnabled(hwnd,TRUE);
  MenuScroll_ApplyMenu(hwnd,menu);
  Check(QueryMaxHeight(menu) > 0,L"re-enabling applies the cap again");
  MenuScroll_Cleanup(hwnd);
  Check(QueryMaxHeight(menu) == 0,L"cleanup clears the main popup cap");
  Check(QueryMaxHeight(submenu) == 0,L"cleanup clears the submenu cap");

  MenuScroll_SetEnabled(hwnd,TRUE);
  MenuScroll_ApplyMenu(hwnd,menu);
  Check(QueryMaxHeight(menu) > 0,L"scrolling can be enabled after cleanup");
  MenuScroll_Cleanup(hwnd);

  SetMenu(hwnd,NULL);
  DestroyMenu(menubar);
  DestroyWindow(hwnd);

  if (g_checks == 0) {
    wprintf(L"FAIL: no checks ran\n");
    return 1;
  }
  if (g_failures != 0) {
    wprintf(L"FAIL: %d of %d checks failed\n",g_failures,g_checks);
    return 1;
  }
  wprintf(L"menu-scroll: %d checks passed\n",g_checks);
  return 0;
}
