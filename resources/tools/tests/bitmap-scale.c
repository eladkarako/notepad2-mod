// uses: BitmapScale.c
//
// Nearest-neighbour bitmap scaling used by the program-wide DPI scaling.
//
// Builds a 400x16 source strip like the toolbar bitmap, scales it to 1200x48
// (300%), and checks every destination pixel against the source mapping. The
// last destination row and column must map to the last source row and column
// instead of rounding past the source buffer.

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "unit_test.h"
#include "BitmapScale.h"

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")

#define SOURCE_WIDTH 400
#define SOURCE_HEIGHT 16
#define SCALED_WIDTH 1200
#define SCALED_HEIGHT 48

static void FillSource(BYTE *bits)
{
  int x,y;

  for (y = 0; y < SOURCE_HEIGHT; y++) {
    for (x = 0; x < SOURCE_WIDTH; x++) {
      BYTE *pixel = bits + ((size_t)y * SOURCE_WIDTH + (size_t)x) * 4;
      pixel[0] = (BYTE)(x & 0xFF);
      pixel[1] = (BYTE)(y * 15);
      pixel[2] = (BYTE)((x * 3 + y * 7) & 0xFF);
      pixel[3] = (BYTE)(0x40 + ((x + y) & 0x3F));
    }
  }
}

int wmain(void)
{
  HDC screen = GetDC(NULL);
  BITMAPINFO bmi;
  void *sourceBits = NULL;
  HBITMAP source;
  HBITMAP scaled;
  BITMAP scaledInfo;
  BYTE *scaledBits;
  BITMAPINFO scaledBmi;
  int mappingOk = 1;
  int x,y;

  ZeroMemory(&bmi,sizeof(bmi));
  bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
  bmi.bmiHeader.biWidth = SOURCE_WIDTH;
  bmi.bmiHeader.biHeight = -SOURCE_HEIGHT;
  bmi.bmiHeader.biPlanes = 1;
  bmi.bmiHeader.biBitCount = 32;
  bmi.bmiHeader.biCompression = BI_RGB;

  source = CreateDIBSection(screen,&bmi,DIB_RGB_COLORS,&sourceBits,NULL,0);
  Check(screen != NULL && source != NULL && sourceBits != NULL,
        L"source toolbar bitmap is created");
  if (source == NULL || sourceBits == NULL) {
    if (source != NULL)
      DeleteObject(source);
    if (screen != NULL)
      ReleaseDC(NULL,screen);
    return UnitFinish();
  }

  FillSource((BYTE *)sourceBits);
  scaled = BitmapScaleNearest(source,SCALED_WIDTH,SCALED_HEIGHT);
  Check(scaled != NULL,L"300 percent scaling returns a bitmap");
  ZeroMemory(&scaledInfo,sizeof(scaledInfo));
  Check(scaled != NULL &&
        GetObject(scaled,sizeof(scaledInfo),&scaledInfo) &&
        scaledInfo.bmWidth == SCALED_WIDTH &&
        scaledInfo.bmHeight == SCALED_HEIGHT,
        L"scaled bitmap has the requested dimensions");

  scaledBits = scaled != NULL
    ? (BYTE *)malloc((size_t)SCALED_WIDTH * SCALED_HEIGHT * 4)
    : NULL;
  scaledBmi = bmi;
  scaledBmi.bmiHeader.biWidth = SCALED_WIDTH;
  scaledBmi.bmiHeader.biHeight = -SCALED_HEIGHT;
  if (scaledBits != NULL) {
    if (GetDIBits(screen,scaled,0,SCALED_HEIGHT,scaledBits,&scaledBmi,
                  DIB_RGB_COLORS) != SCALED_HEIGHT)
      mappingOk = 0;
    else {
      for (y = 0; y < SCALED_HEIGHT && mappingOk; y++) {
        int sy = (int)((size_t)y * SOURCE_HEIGHT / SCALED_HEIGHT);
        for (x = 0; x < SCALED_WIDTH; x++) {
          int sx = (int)((size_t)x * SOURCE_WIDTH / SCALED_WIDTH);
          const BYTE *expected = (const BYTE *)sourceBits +
            ((size_t)sy * SOURCE_WIDTH + (size_t)sx) * 4;
          const BYTE *actual = scaledBits +
            ((size_t)y * SCALED_WIDTH + (size_t)x) * 4;
          if (memcmp(expected,actual,4) != 0) {
            mappingOk = 0;
            break;
          }
        }
      }
    }
  }
  Check(mappingOk,L"every scaled pixel copies its in-bounds source pixel");

  if (scaledBits != NULL) {
    const BYTE *last = (const BYTE *)sourceBits +
      ((size_t)(SOURCE_HEIGHT - 1) * SOURCE_WIDTH +
       (size_t)(SOURCE_WIDTH - 1)) * 4;
    const BYTE *actualLast = scaledBits +
      ((size_t)(SCALED_HEIGHT - 1) * SCALED_WIDTH +
       (size_t)(SCALED_WIDTH - 1)) * 4;
    Check(memcmp(last,actualLast,4) == 0,
          L"last scaled pixel maps to the last source pixel");
  }
  else
    Check(FALSE,L"scaled pixels can be read back");

  Check(BitmapScaleNearest(NULL,10,10) == NULL,
        L"NULL source bitmap fails cleanly");
  Check(BitmapScaleNearest(source,0,10) == NULL &&
        BitmapScaleNearest(source,10,0) == NULL,
        L"zero target dimensions fail cleanly");

  free(scaledBits);
  if (scaled != NULL)
    DeleteObject(scaled);
  DeleteObject(source);
  ReleaseDC(NULL,screen);
  return UnitFinish();
}
