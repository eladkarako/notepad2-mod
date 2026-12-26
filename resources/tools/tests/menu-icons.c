// uses: MenuIcons.c
//
// Menu icon unit test.
//
// Loads the embedded IDR_MENUICONS resource from the built application, builds
// a menu with normal, checked, radio, disabled, separator, unknown and popup
// entries, and verifies that MenuIcons applies semi-transparent sunken 32bpp
// bitmaps to the mapped commands, selects composite variants for checked and
// radio items, caches bitmaps, and clears everything when disabled.
//
// The application under test is taken from NP2_TEST_EXE, or from
// bin/x64/Release/notepad2_x64.exe relative to the repository root. The test exits
// with 77 (skip) when no executable is available.

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <wchar.h>

#include "resource.h"
#include "MenuIcons.h"

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")

#define EXIT_SKIP 77

HINSTANCE g_hInstance = NULL;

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

static BOOL FindApplicationPath(WCHAR *buffer,size_t count)
{
  DWORD length = GetEnvironmentVariableW(L"NP2_TEST_EXE",buffer,(DWORD)count);
  if (length > 0 && length < count &&
      GetFileAttributesW(buffer) != INVALID_FILE_ATTRIBUTES)
    return TRUE;

  wcscpy_s(buffer,count,L"bin\\x64\\Release\\notepad2_x64.exe");
  if (GetFileAttributesW(buffer) != INVALID_FILE_ATTRIBUTES)
    return TRUE;

  wcscpy_s(buffer,count,L"bin\\x64\\Debug\\notepad2_x64.exe");
  return GetFileAttributesW(buffer) != INVALID_FILE_ATTRIBUTES;
}

static LRESULT CALLBACK TestWndProc(HWND hwnd,UINT msg,WPARAM wParam,LPARAM lParam)
{
  return DefWindowProcW(hwnd,msg,wParam,lParam);
}

static HWND CreateTestWindow(HINSTANCE hInstance)
{
  WNDCLASSW wc;
  ZeroMemory(&wc,sizeof(wc));
  wc.lpfnWndProc = TestWndProc;
  wc.hInstance = hInstance;
  wc.lpszClassName = L"Notepad2MenuIconsTest";
  RegisterClassW(&wc);

  return CreateWindowExW(0,wc.lpszClassName,L"MenuIconsTest",WS_OVERLAPPEDWINDOW,
                         0,0,100,100,NULL,NULL,hInstance,NULL);
}

static HBITMAP GetItemBitmap(HMENU menu,UINT item)
{
  MENUITEMINFOW mii;
  ZeroMemory(&mii,sizeof(mii));
  mii.cbSize = sizeof(mii);
  mii.fMask = MIIM_BITMAP;
  if (!GetMenuItemInfoW(menu,item,TRUE,&mii))
    return NULL;
  return mii.hbmpItem;
}

typedef struct {
  int width;
  int height;
  int nontransparent;
  int semitransparent;
  int fullyOpaque;
  int bright;
  int dark;
  int blueish;
} BITMAPSTATS;

static BOOL InspectBitmap(HBITMAP hbmp,BITMAPSTATS *stats)
{
  DIBSECTION ds;
  const unsigned char *bits;
  int x,y;

  ZeroMemory(stats,sizeof(*stats));
  if (!hbmp)
    return FALSE;
  ZeroMemory(&ds,sizeof(ds));
  if (GetObjectW(hbmp,sizeof(ds),&ds) != sizeof(ds))
    return FALSE;
  if (ds.dsBm.bmBitsPixel != 32 || ds.dsBm.bmBits == NULL)
    return FALSE;

  stats->width = ds.dsBm.bmWidth;
  stats->height = ds.dsBm.bmHeight;
  bits = (const unsigned char *)ds.dsBm.bmBits;
  for (y = 0; y < stats->height; y++) {
    for (x = 0; x < stats->width; x++) {
      const unsigned char *px = bits + (y * stats->width + x) * 4;
      unsigned int a = px[3];
      if (a == 0)
        continue;
      stats->nontransparent++;
      if (a < 255)
        stats->semitransparent++;
      else
        stats->fullyOpaque++;
      if (px[0] > 200 && px[1] > 200 && px[2] > 200)
        stats->bright++;
      if (px[3] > 0 && px[0] < 80 && px[1] < 80 && px[2] < 80)
        stats->dark++;
      if (px[0] > px[2] + 10)
        stats->blueish++;
    }
  }
  return TRUE;
}

int wmain(void)
{
  WCHAR appPath[MAX_PATH];
  HINSTANCE appModule;
  HINSTANCE instance = GetModuleHandleW(NULL);
  HWND hwnd;
  HMENU menubar,menu,submenu;
  HBITMAP normal,checked,radio,disabled,popup,child,unknown;
  BITMAPSTATS stats;
  MENUITEMINFOW mii;

  if (!FindApplicationPath(appPath,_countof(appPath))) {
    wprintf(L"SKIP: notepad2.exe not found\n");
    return EXIT_SKIP;
  }

  appModule = (HINSTANCE)LoadLibraryExW(appPath,NULL,LOAD_LIBRARY_AS_DATAFILE);
  if (!appModule) {
    wprintf(L"FAIL: could not load %ls (error %lu)\n",appPath,GetLastError());
    return 1;
  }
  g_hInstance = appModule;

  Check(FindResourceW(appModule,MAKEINTRESOURCEW(IDR_MENUICONS),RT_RCDATA) != NULL,
        L"embedded menu icon resource is present");

  hwnd = CreateTestWindow(instance);
  if (!hwnd) {
    wprintf(L"FAIL: could not create test window\n");
    FreeLibrary(appModule);
    return 1;
  }

  menubar = CreateMenu();
  menu = CreatePopupMenu();
  submenu = CreatePopupMenu();
  if (!menubar || !menu || !submenu) {
    wprintf(L"FAIL: could not create menus\n");
    DestroyWindow(hwnd);
    FreeLibrary(appModule);
    return 1;
  }

  AppendMenuW(menu,MF_STRING,IDM_FILE_NEW,L"&New\tCtrl+N");
  AppendMenuW(menu,MF_STRING,IDM_VIEW_WORDWRAP,L"Word W&rap\tCtrl+W");
  AppendMenuW(menu,MF_SEPARATOR,0,NULL);
  AppendMenuW(menu,MF_STRING,IDM_VIEW_MARKOCCURRENCES_RED,L"&Red");
  AppendMenuW(menu,MF_STRING,IDM_VIEW_MARKOCCURRENCES_BLUE,L"&Blue");
  AppendMenuW(menu,MF_STRING,IDM_VIEW_SCHEME,L"&Syntax Scheme...\tF12");
  AppendMenuW(menu,MF_STRING,99999,L"Unmapped item");
  AppendMenuW(submenu,MF_STRING,CMD_RELOADASCIIASUTF8,L"As UFT-&8\tShift+F8");
  AppendMenuW(menu,MF_STRING|MF_POPUP,(UINT_PTR)submenu,L"&Reload");

  EnableMenuItem(menu,IDM_VIEW_SCHEME,MF_BYCOMMAND|MF_GRAYED);
  CheckMenuItem(menu,IDM_VIEW_WORDWRAP,MF_BYCOMMAND|MF_CHECKED);
  CheckMenuRadioItem(menu,IDM_VIEW_MARKOCCURRENCES_OFF,
                     IDM_VIEW_MARKOCCURRENCES_RED,
                     IDM_VIEW_MARKOCCURRENCES_BLUE,MF_BYCOMMAND);

  AppendMenuW(menubar,MF_STRING|MF_POPUP,(UINT_PTR)menu,L"&Test");
  Check(SetMenu(hwnd,menubar) != FALSE,L"test menu is attached to the window");

  // Disabled by default: applying must not touch any menu item.
  MenuIcons_ApplyMenu(hwnd,menu);
  Check(GetItemBitmap(menu,0) == NULL,L"icons must stay off while disabled");

  MenuIcons_SetEnabled(hwnd,TRUE);
  MenuIcons_ApplyMenu(hwnd,menu);

  normal = GetItemBitmap(menu,0);
  checked = GetItemBitmap(menu,1);
  radio = GetItemBitmap(menu,4);
  disabled = GetItemBitmap(menu,5);
  unknown = GetItemBitmap(menu,6);
  popup = GetItemBitmap(menu,7);
  child = GetItemBitmap(submenu,0);

  Check(GetItemBitmap(menu,2) == NULL,L"separator has no icon");
  Check(unknown == NULL,L"unmapped item has no icon");
  Check(normal != NULL,L"normal item gets an icon");
  Check(checked != NULL,L"checked item gets an icon");
  Check(radio != NULL,L"radio item gets an icon");
  Check(disabled != NULL,L"disabled item keeps its icon");
  Check(popup != NULL,L"popup entry gets an icon");
  Check(child != NULL,L"submenu entry gets an icon");

  Check(normal != checked,L"checked item uses a composite bitmap");
  Check(checked != radio,L"radio item uses a composite bitmap");
  Check(radio != normal,L"radio and normal bitmaps differ");

  Check(InspectBitmap(normal,&stats),L"normal icon is a 32bpp DIB section");
  Check(stats.width == stats.height && stats.width >= 8 && stats.width <= 128,
        L"icon is square and scaled to a plausible size");
  Check(stats.nontransparent > 0,L"icon has visible pixels");
  Check(stats.semitransparent > 0 && stats.fullyOpaque == 0,
        L"icon is semi-transparent (no fully opaque pixels)");
  Check(stats.bright > 0 && stats.dark > 0,
        L"icon has sunken highlight and shadow pixels");

  Check(InspectBitmap(checked,&stats),L"checked icon is a 32bpp DIB section");
  Check(stats.blueish > 0,L"checked variant contains the highlight badge");

  Check(InspectBitmap(radio,&stats),L"radio icon is a 32bpp DIB section");
  Check(stats.blueish > 0,L"radio variant contains the highlight badge");

  // Applying again reuses the cached bitmaps.
  MenuIcons_ApplyMenu(hwnd,menu);
  Check(GetItemBitmap(menu,0) == normal,L"normal icon is cached");
  Check(GetItemBitmap(menu,1) == checked,L"checked icon is cached");
  Check(GetItemBitmap(menu,4) == radio,L"radio icon is cached");
  Check(GetItemBitmap(submenu,0) == child,L"submenu icon is cached");

  {
    MENUITEMINFOW probeMii;
    ZeroMemory(&probeMii,sizeof(probeMii));
    probeMii.cbSize = sizeof(probeMii);
    probeMii.fMask = MIIM_FTYPE | MIIM_ID | MIIM_STATE | MIIM_SUBMENU | MIIM_BITMAP;
    Check(GetMenuItemInfoW(menu,0,TRUE,&probeMii) != FALSE &&
          probeMii.wID == IDM_FILE_NEW && probeMii.hbmpItem == normal,
          L"combined menu item query returns the command and bitmap");
  }

  // A theme change clears the menu references and the cache.
  MenuIcons_NotifyThemeChanged(hwnd);
  Check(GetItemBitmap(menu,0) == NULL,L"theme change clears main menu icons");
  MenuIcons_ApplyMenu(hwnd,menu);
  normal = GetItemBitmap(menu,0);
  Check(normal != NULL,L"icons are rebuilt after a theme change");

  // Turning the option off removes every attached bitmap.
  MenuIcons_SetEnabled(hwnd,FALSE);
  ZeroMemory(&mii,sizeof(mii));
  mii.cbSize = sizeof(mii);
  mii.fMask = MIIM_BITMAP;
  GetMenuItemInfoW(menu,0,TRUE,&mii);
  Check(mii.hbmpItem == NULL,L"disabling removes main menu icons");
  Check(GetItemBitmap(submenu,0) == NULL,L"disabling removes submenu icons");

  // Cleanup is safe after disabling and can load the resource again.
  MenuIcons_Cleanup(hwnd);
  MenuIcons_SetEnabled(hwnd,TRUE);
  MenuIcons_ApplyMenu(hwnd,menu);
  Check(GetItemBitmap(menu,0) != NULL,L"icons reload after cleanup");
  MenuIcons_Cleanup(hwnd);

  SetMenu(hwnd,NULL);
  DestroyMenu(menubar);
  DestroyWindow(hwnd);
  FreeLibrary(appModule);

  if (g_checks == 0) {
    wprintf(L"FAIL: no checks ran\n");
    return 1;
  }
  if (g_failures != 0) {
    wprintf(L"FAIL: %d of %d checks failed\n",g_failures,g_checks);
    return 1;
  }
  wprintf(L"menu-icons: %d checks passed\n",g_checks);
  return 0;
}
