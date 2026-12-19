// uses: MenuScroll.c
//
// MenuScroll ownership and state edge cases: NULL owner and menu arguments,
// disabling before anything was applied, cleanup while disabled, deeply
// nested submenus and independent owner windows.

#include "unit_test.h"
#include "MenuScroll.h"

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")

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

static LRESULT CALLBACK EmptyProc(HWND hwnd,UINT msg,WPARAM wParam,LPARAM lParam)
{
  return DefWindowProcW(hwnd,msg,wParam,lParam);
}

static HWND CreateOwner(HINSTANCE instance,const WCHAR *className)
{
  return CreateWindowExW(0,className,L"Owner",WS_OVERLAPPEDWINDOW,
                         40,40,300,220,NULL,NULL,instance,NULL);
}

int wmain(void)
{
  HINSTANCE instance = GetModuleHandleW(NULL);
  WNDCLASSW wc;
  HWND first,second;
  HMENU bar1,menu1,sub1,deep1,bar2,menu2;
  int expected;

  ZeroMemory(&wc,sizeof(wc));
  wc.lpfnWndProc = EmptyProc;
  wc.hInstance = instance;
  wc.lpszClassName = L"Notepad2MenuScrollOwnerTest";
  RegisterClassW(&wc);

  first = CreateOwner(instance,wc.lpszClassName);
  second = CreateOwner(instance,wc.lpszClassName);
  Check(first != NULL && second != NULL,L"two owner windows created");
  if (first == NULL || second == NULL) {
    if (first != NULL)
      DestroyWindow(first);
    if (second != NULL)
      DestroyWindow(second);
    return 1;
  }
  ShowWindow(first,SW_SHOWNOACTIVATE);
  ShowWindow(second,SW_SHOWNOACTIVATE);

  bar1 = CreateMenu();
  menu1 = CreatePopupMenu();
  sub1 = CreatePopupMenu();
  deep1 = CreatePopupMenu();
  bar2 = CreateMenu();
  menu2 = CreatePopupMenu();
  if (!bar1 || !menu1 || !sub1 || !deep1 || !bar2 || !menu2) {
    Check(FALSE,L"menus created");
    return 1;
  }

  AppendMenuW(menu1,MF_STRING,20101,L"One");
  AppendMenuW(sub1,MF_STRING,20102,L"Two");
  AppendMenuW(deep1,MF_STRING,20103,L"Three");
  AppendMenuW(sub1,MF_STRING|MF_POPUP,(UINT_PTR)deep1,L"Deep");
  AppendMenuW(menu1,MF_STRING|MF_POPUP,(UINT_PTR)sub1,L"Sub");
  AppendMenuW(bar1,MF_STRING|MF_POPUP,(UINT_PTR)menu1,L"Top");
  SetMenu(first,bar1);

  AppendMenuW(menu2,MF_STRING,20104,L"Other");
  AppendMenuW(bar2,MF_STRING|MF_POPUP,(UINT_PTR)menu2,L"OtherTop");
  SetMenu(second,bar2);

  // Disabled APIs are harmless with NULL or real handles, and disabling
  // without a previous enable does not touch a menu.
  MenuScroll_SetEnabled(NULL,FALSE);
  MenuScroll_ApplyMenu(NULL,menu1);
  MenuScroll_ApplyMenu(first,NULL);
  MenuScroll_Cleanup(NULL);
  Check(QueryMaxHeight(menu1) == 0,L"disabled calls leave the menu uncapped");

  MenuScroll_SetEnabled(first,FALSE);
  Check(QueryMaxHeight(menu1) == 0,L"disabling while already disabled does nothing");

  // NULL owner is allowed by the API and falls back to the primary monitor.
  MenuScroll_SetEnabled(first,TRUE);
  MenuScroll_ApplyMenu(NULL,menu2);
  Check(QueryMaxHeight(menu2) > 0,L"NULL owner still applies the work-area cap");

  // Applying to one window's menu caps the whole nested tree and does not
  // affect the other window.
  MenuScroll_ApplyMenu(first,menu1);
  expected = QueryMaxHeight(menu2);
  Check(QueryMaxHeight(menu1) > 0,L"main popup is capped");
  Check(QueryMaxHeight(sub1) > 0,L"first-level submenu is capped");
  Check(QueryMaxHeight(deep1) > 0,L"nested submenu is capped");
  Check(QueryMaxHeight(menu1) <= expected,
        L"main popup cap does not exceed the generic work-area cap");
  Check(QueryMaxHeight(sub1) == expected && QueryMaxHeight(deep1) == expected,
        L"submenus use the full work-area cap");

  // Cleanup clears the owner's nested tree and resets the global flag.
  MenuScroll_Cleanup(first);
  Check(QueryMaxHeight(menu1) == 0 && QueryMaxHeight(sub1) == 0 &&
        QueryMaxHeight(deep1) == 0,
        L"cleanup clears the whole nested tree");

  MenuScroll_ApplyMenu(first,menu1);
  Check(QueryMaxHeight(menu1) == 0,
        L"apply after cleanup is a no-op until enabled again");

  // A fresh enable and cleanup on the second owner works independently.
  MenuScroll_SetEnabled(second,TRUE);
  MenuScroll_ApplyMenu(second,menu2);
  Check(QueryMaxHeight(menu2) > 0,L"second owner can be enabled after cleanup");
  MenuScroll_SetEnabled(second,FALSE);
  Check(QueryMaxHeight(menu2) == 0,
        L"disabling clears the passed owner's menu");

  // Disabling through a different owner lifts the global flag without
  // clearing another window's menu.
  MenuScroll_SetEnabled(second,TRUE);
  MenuScroll_ApplyMenu(second,menu2);
  MenuScroll_SetEnabled(first,FALSE);
  Check(QueryMaxHeight(menu2) > 0,
        L"disabling another owner leaves this menu capped");
  MenuScroll_SetEnabled(second,TRUE);
  MenuScroll_SetEnabled(second,FALSE);
  Check(QueryMaxHeight(menu2) == 0,
        L"the second owner's menu can still be cleared afterwards");
  MenuScroll_Cleanup(second);

  SetMenu(first,NULL);
  SetMenu(second,NULL);
  DestroyMenu(bar1);
  DestroyMenu(bar2);
  DestroyWindow(first);
  DestroyWindow(second);
  return UnitFinish();
}
