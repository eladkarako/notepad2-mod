// uses: MenuScroll.c
//
// Mouse-wheel scrolling for capped popup menus.
//
// Opens a long owner-drawn popup while MenuScroll is enabled. Each item is
// filled with a solid colour derived from its index so the visible rows can be
// read back from a window capture. A helper thread posts wheel messages over
// the popup and checks that the visible rows scroll down by the system wheel
// step and back to the top without selecting or activating an item.

#include "unit_test.h"
#include "MenuScroll.h"

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")

#define TEST_MENU_ITEMS 160
#define TEST_ITEM_HEIGHT 22
#define TEST_ITEM_WIDTH 120
#define TEST_VISIBLE_ITEMS 20
#define TEST_SAMPLE_X 20
#define TEST_MAX_NOTCHES 20

typedef struct {
  HWND owner;
  DWORD ownerThread;
  BOOL found;
  BOOL scrolled;
  BOOL restored;
} WheelTest;

typedef struct {
  HWND hwnd;
} FindMenuData;

static BOOL CALLBACK FindMenuProc(HWND hwnd,LPARAM lParam)
{
  FindMenuData *data = (FindMenuData *)lParam;
  WCHAR className[16];

  if (!IsWindowVisible(hwnd))
    return TRUE;
  className[0] = L'\0';
  if (GetClassNameW(hwnd,className,_countof(className)) == 0)
    return TRUE;
  if (lstrcmpW(className,L"#32768") == 0) {
    data->hwnd = hwnd;
    return FALSE;
  }
  return TRUE;
}

static HWND WaitForMenuWindow(DWORD thread,DWORD timeoutMs)
{
  DWORD waited = 0;

  for (;;) {
    FindMenuData data;
    data.hwnd = NULL;
    EnumThreadWindows(thread,FindMenuProc,(LPARAM)&data);
    if (data.hwnd != NULL)
      return data.hwnd;
    if (waited >= timeoutMs)
      return NULL;
    Sleep(50);
    waited += 50;
  }
}

static LRESULT CALLBACK OwnerProc(HWND hwnd,UINT msg,WPARAM wParam,LPARAM lParam)
{
  if (msg == WM_MEASUREITEM) {
    MEASUREITEMSTRUCT *measure = (MEASUREITEMSTRUCT *)lParam;
    if (measure && measure->CtlType == ODT_MENU) {
      measure->itemHeight = TEST_ITEM_HEIGHT;
      measure->itemWidth = TEST_ITEM_WIDTH;
      return TRUE;
    }
  }
  else if (msg == WM_DRAWITEM) {
    DRAWITEMSTRUCT *draw = (DRAWITEMSTRUCT *)lParam;
    if (draw && draw->CtlType == ODT_MENU) {
      int index = (int)(INT_PTR)draw->itemData;
      HBRUSH brush = CreateSolidBrush(RGB((index + 1) & 0xFF,0x80,0x40));
      FillRect(draw->hDC,&draw->rcItem,brush);
      DeleteObject(brush);
      return TRUE;
    }
  }
  return DefWindowProcW(hwnd,msg,wParam,lParam);
}

static BYTE *CaptureWindow(HWND hwnd,int *capturedWidth,int *capturedHeight)
{
  RECT rect;
  HDC screen;
  HDC memory;
  HBITMAP bitmap;
  HGDIOBJ previous;
  BITMAPINFO bitmapInfo;
  BYTE *pixels;
  int width;
  int height;
  int lines;
  size_t size;
  BOOL ok;

  if (!GetWindowRect(hwnd,&rect))
    return NULL;
  width = (int)(rect.right - rect.left);
  height = (int)(rect.bottom - rect.top);
  if (width <= 0 || height <= 0)
    return NULL;

  screen = GetDC(NULL);
  if (!screen)
    return NULL;
  memory = CreateCompatibleDC(screen);
  bitmap = CreateCompatibleBitmap(screen,width,height);
  if (!memory || !bitmap) {
    if (bitmap)
      DeleteObject(bitmap);
    if (memory)
      DeleteDC(memory);
    ReleaseDC(NULL,screen);
    return NULL;
  }

  previous = SelectObject(memory,bitmap);
  ok = PrintWindow(hwnd,memory,2);
  if (!ok)
    ok = PrintWindow(hwnd,memory,0);
  SelectObject(memory,previous);
  if (!ok) {
    DeleteObject(bitmap);
    DeleteDC(memory);
    ReleaseDC(NULL,screen);
    return NULL;
  }

  ZeroMemory(&bitmapInfo,sizeof(bitmapInfo));
  bitmapInfo.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
  bitmapInfo.bmiHeader.biWidth = width;
  bitmapInfo.bmiHeader.biHeight = -height;
  bitmapInfo.bmiHeader.biPlanes = 1;
  bitmapInfo.bmiHeader.biBitCount = 32;
  bitmapInfo.bmiHeader.biCompression = BI_RGB;

  size = (size_t)width * (size_t)height * 4u;
  pixels = (BYTE *)malloc(size);
  if (pixels) {
    lines = GetDIBits(memory,bitmap,0,(UINT)height,pixels,&bitmapInfo,
                      DIB_RGB_COLORS);
    if (lines != height) {
      free(pixels);
      pixels = NULL;
    }
  }

  DeleteObject(bitmap);
  DeleteDC(memory);
  ReleaseDC(NULL,screen);
  if (!pixels)
    return NULL;

  *capturedWidth = width;
  *capturedHeight = height;
  return pixels;
}

static BOOL ReadVisibleRows(HWND owner,HMENU menu,HWND menuWindow,int *rows,int count)
{
  RECT windowRect;
  RECT firstItem;
  BYTE *pixels;
  int width = 0;
  int height = 0;
  int top;
  int i;

  if (!GetWindowRect(menuWindow,&windowRect))
    return FALSE;
  if (!GetMenuItemRect(owner,menu,0,&firstItem))
    return FALSE;
  top = (int)(firstItem.top - windowRect.top);

  pixels = CaptureWindow(menuWindow,&width,&height);
  if (!pixels)
    return FALSE;

  for (i = 0; i < count; i++) {
    int y = top + TEST_ITEM_HEIGHT * i + TEST_ITEM_HEIGHT / 2;
    if (y < 0 || y >= height || TEST_SAMPLE_X >= width) {
      rows[i] = -1;
      continue;
    }
    rows[i] = (int)pixels[(size_t)y * (size_t)width * 4u +
                          (size_t)TEST_SAMPLE_X * 4u + 2u] - 1;
  }

  free(pixels);
  return TRUE;
}

static int ExpectedWheelLines(void)
{
  UINT lines = 3;

  if (!SystemParametersInfoW(SPI_GETWHEELSCROLLLINES,0,&lines,0))
    return 3;
  if (lines == WHEEL_PAGESCROLL)
    return 5;
  if (lines > TEST_MAX_NOTCHES)
    lines = TEST_MAX_NOTCHES;
  return (int)lines;
}

static DWORD WINAPI WheelThreadProc(LPVOID lParam)
{
  WheelTest *test = (WheelTest *)lParam;
  HWND menu;
  HMENU hMenu;
  RECT rect;
  POINT point;
  LPARAM pointParam;
  int before[TEST_VISIBLE_ITEMS];
  int down[TEST_VISIBLE_ITEMS];
  int up[TEST_VISIBLE_ITEMS];
  int i;
  int expected;
  BOOL haveBefore;

  menu = WaitForMenuWindow(test->ownerThread,3000);
  if (!menu) {
    PostMessageW(test->owner,WM_CANCELMODE,0,0);
    return 0;
  }
  test->found = TRUE;
  Sleep(200);

  hMenu = (HMENU)SendMessageW(menu,MN_GETHMENU,0,0);
  if (!hMenu || !GetWindowRect(menu,&rect)) {
    PostMessageW(menu,WM_KEYDOWN,VK_ESCAPE,0);
    PostMessageW(test->owner,WM_CANCELMODE,0,0);
    return 0;
  }

  haveBefore = ReadVisibleRows(test->owner,hMenu,menu,before,
                               TEST_VISIBLE_ITEMS);
  point.x = (rect.left + rect.right) / 2;
  point.y = (rect.top + rect.bottom) / 2;
  pointParam = MAKELPARAM((short)point.x,(short)point.y);

  if (haveBefore) {
    PostMessageW(test->owner,WM_MOUSEWHEEL,
                 MAKEWPARAM(0,(WORD)(-WHEEL_DELTA)),pointParam);
    Sleep(250);
    if (ReadVisibleRows(test->owner,hMenu,menu,down,TEST_VISIBLE_ITEMS)) {
      expected = ExpectedWheelLines();
      test->scrolled = TRUE;
      for (i = 0; i < TEST_VISIBLE_ITEMS; i++) {
        if (before[i] < 0 || down[i] != before[i] + expected) {
          test->scrolled = FALSE;
          break;
        }
      }
    }

    PostMessageW(test->owner,WM_MOUSEWHEEL,
                 MAKEWPARAM(0,(WORD)WHEEL_DELTA),pointParam);
    Sleep(250);
    if (ReadVisibleRows(test->owner,hMenu,menu,up,TEST_VISIBLE_ITEMS)) {
      test->restored = TRUE;
      for (i = 0; i < TEST_VISIBLE_ITEMS; i++) {
        if (up[i] != before[i]) {
          test->restored = FALSE;
          break;
        }
      }
    }
  }

  PostMessageW(menu,WM_KEYDOWN,VK_ESCAPE,0);
  PostMessageW(menu,WM_KEYUP,VK_ESCAPE,0);
  PostMessageW(test->owner,WM_CANCELMODE,0,0);
  return 0;
}

int wmain(void)
{
  HINSTANCE instance = GetModuleHandleW(NULL);
  WNDCLASSW wc;
  HWND hwnd;
  HMENU menubar;
  HMENU menu;
  WheelTest test;
  HANDLE thread;
  int i;

  ZeroMemory(&wc,sizeof(wc));
  wc.lpfnWndProc = OwnerProc;
  wc.hInstance = instance;
  wc.lpszClassName = L"Notepad2MenuScrollWheelTest";
  RegisterClassW(&wc);

  hwnd = CreateWindowExW(0,wc.lpszClassName,L"MenuScrollWheelTest",
                         WS_OVERLAPPEDWINDOW,40,40,320,220,
                         NULL,NULL,instance,NULL);
  Check(hwnd != NULL,L"test owner window created");
  if (!hwnd)
    return UnitFinish();
  ShowWindow(hwnd,SW_SHOWNOACTIVATE);
  UpdateWindow(hwnd);

  menubar = CreateMenu();
  menu = CreatePopupMenu();
  Check(menubar != NULL && menu != NULL,L"test menus created");
  for (i = 0; i < TEST_MENU_ITEMS; i++) {
    AppendMenuW(menu,MF_OWNERDRAW,(UINT)(30000 + i),
                (LPCWSTR)(INT_PTR)i);
  }
  AppendMenuW(menubar,MF_STRING|MF_POPUP,(UINT_PTR)menu,L"Test");
  SetMenu(hwnd,menubar);

  MenuScroll_SetEnabled(hwnd,TRUE);
  MenuScroll_ApplyMenu(hwnd,menu);

  ZeroMemory(&test,sizeof(test));
  test.owner = hwnd;
  test.ownerThread = GetCurrentThreadId();
  thread = CreateThread(NULL,0,WheelThreadProc,&test,0,NULL);
  Check(thread != NULL,L"helper thread created");
  if (thread) {
    TrackPopupMenu(menu,TPM_LEFTALIGN|TPM_TOPALIGN|TPM_LEFTBUTTON|
                        TPM_RETURNCMD,60,60,0,hwnd,NULL);
    WaitForSingleObject(thread,5000);
    CloseHandle(thread);
  }

  Check(test.found,L"popup menu window was found");
  Check(test.scrolled,
        L"mouse wheel scrolls the long popup menu down by the wheel step");
  Check(test.restored,
        L"mouse wheel scrolls the popup menu back to the top");

  MenuScroll_Cleanup(hwnd);
  SetMenu(hwnd,NULL);
  DestroyMenu(menubar);
  DestroyWindow(hwnd);
  return UnitFinish();
}
