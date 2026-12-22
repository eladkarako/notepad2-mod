/******************************************************************************
*
* Notepad2-mod
*
* MenuIcons.h
*   Opt-in Fluent UI System Icons for menus
*
* See README.md for more information about this source code.
* See LICENSE for details about distribution and modification.
*
******************************************************************************/

#ifndef NOTEPAD2_MENUICONS_H
#define NOTEPAD2_MENUICONS_H

#include <windows.h>

void MenuIcons_SetEnabled(HWND,BOOL);
void MenuIcons_SetDpiScale(int);
void MenuIcons_ApplyMenu(HWND,HMENU);
void MenuIcons_NotifyThemeChanged(HWND);
void MenuIcons_Cleanup(HWND);

#endif
