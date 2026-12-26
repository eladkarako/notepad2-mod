/******************************************************************************
*
* Notepad2-mod
*
* BitmapScale.h
*   Nearest-neighbour bitmap scaling for program-wide DPI scaling
*
* See README.md for more information about this source code.
* See LICENSE for details about distribution and modification.
*
******************************************************************************/

#ifndef NOTEPAD2_BITMAPSCALE_H
#define NOTEPAD2_BITMAPSCALE_H

#include <windows.h>

#ifdef __cplusplus
extern "C" {
#endif

// Scales a bitmap to the requested dimensions by copying the nearest source
// pixel. 32-bit sources keep their alpha channel; other formats become opaque.
HBITMAP BitmapScaleNearest(HBITMAP hbmpSrc,int cx,int cy);

#ifdef __cplusplus
}
#endif

#endif // NOTEPAD2_BITMAPSCALE_H
