/******************************************************************************
*
* Notepad2-mod
*
* MenuScroll.h
*   Opt-in scrolling for long native menus
*
* See README.md for more information about this source code.
* See LICENSE for details about distribution and modification.
*
******************************************************************************/

#ifndef MENUSCROLL_H
#define MENUSCROLL_H

#include <windows.h>

#ifdef __cplusplus
extern "C" {
#endif

void MenuScroll_SetEnabled(HWND hwndOwner,BOOL bEnable);
void MenuScroll_SetDpiScale(int iPercent);
void MenuScroll_ApplyMenu(HWND hwndOwner,HMENU hMenu);
void MenuScroll_Cleanup(HWND hwndOwner);

#ifdef __cplusplus
}
#endif

#endif // MENUSCROLL_H
