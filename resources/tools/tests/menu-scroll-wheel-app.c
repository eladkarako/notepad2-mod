// Long-menu wheel scrolling in the built application.
//
// Opens the Settings menu through the menu bar while ScrollMenus is enabled,
// posts mouse-wheel messages over the popup, and checks that the rendered menu
// content scrolls down and returns to the top. A second run with ScrollMenus
// disabled checks that the menu is left uncapped; Windows itself may scroll a
// natural menu that is taller than the work area, while a menu that fits must
// ignore the wheel.

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "integration_test.h"
#include "resource.h"

typedef struct {
  DWORD pid;
  HWND hwnd;
} PopupSearch;

typedef struct {
  int width;
  int height;
  BYTE *pixels;
} WindowCapture;

static BOOL CALLBACK FindPopupProc(HWND hwnd,LPARAM lParam)
{
  PopupSearch *search = (PopupSearch *)lParam;
  DWORD pid = 0;
  WCHAR className[64];

  GetWindowThreadProcessId(hwnd,&pid);
  if (pid != search->pid || !IsWindowVisible(hwnd))
    return TRUE;
  className[0] = L'\0';
  GetClassNameW(hwnd,className,_countof(className));
  if (lstrcmpW(className,L"#32768") == 0) {
    search->hwnd = hwnd;
    return FALSE;
  }
  return TRUE;
}

static HWND WaitForPopup(DWORD pid,DWORD timeoutMs)
{
  DWORD waited = 0;

  for (;;) {
    PopupSearch search;
    search.pid = pid;
    search.hwnd = NULL;
    EnumWindows(FindPopupProc,(LPARAM)&search);
    if (search.hwnd != NULL)
      return search.hwnd;
    if (waited >= timeoutMs)
      return NULL;
    Sleep(50);
    waited += 50;
  }
}

static void FreeCapture(WindowCapture *capture)
{
  free(capture->pixels);
  capture->pixels = NULL;
  capture->width = 0;
  capture->height = 0;
}

static BOOL CaptureWindow(HWND hwnd,WindowCapture *capture)
{
  RECT rect;
  HDC screen;
  HDC memory;
  HBITMAP bitmap;
  HGDIOBJ previous;
  BITMAPINFO bitmapInfo;
  size_t size;
  int lines;
  BOOL ok;

  ZeroMemory(capture,sizeof(*capture));
  if (!GetWindowRect(hwnd,&rect))
    return FALSE;
  capture->width = (int)(rect.right - rect.left);
  capture->height = (int)(rect.bottom - rect.top);
  if (capture->width <= 0 || capture->height <= 0)
    return FALSE;

  screen = GetDC(NULL);
  if (!screen)
    return FALSE;
  memory = CreateCompatibleDC(screen);
  bitmap = CreateCompatibleBitmap(screen,capture->width,capture->height);
  if (!memory || !bitmap) {
    if (bitmap)
      DeleteObject(bitmap);
    if (memory)
      DeleteDC(memory);
    ReleaseDC(NULL,screen);
    return FALSE;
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
    return FALSE;
  }

  ZeroMemory(&bitmapInfo,sizeof(bitmapInfo));
  bitmapInfo.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
  bitmapInfo.bmiHeader.biWidth = capture->width;
  bitmapInfo.bmiHeader.biHeight = -capture->height;
  bitmapInfo.bmiHeader.biPlanes = 1;
  bitmapInfo.bmiHeader.biBitCount = 32;
  bitmapInfo.bmiHeader.biCompression = BI_RGB;

  size = (size_t)capture->width * (size_t)capture->height * 4u;
  capture->pixels = (BYTE *)malloc(size);
  if (capture->pixels) {
    lines = GetDIBits(memory,bitmap,0,(UINT)capture->height,
                      capture->pixels,&bitmapInfo,DIB_RGB_COLORS);
    if (lines != capture->height) {
      FreeCapture(capture);
      ok = FALSE;
    }
  }
  else
    ok = FALSE;

  DeleteObject(bitmap);
  DeleteDC(memory);
  ReleaseDC(NULL,screen);
  return ok && capture->pixels != NULL;
}

static BOOL CapturesSameSize(const WindowCapture *a,const WindowCapture *b)
{
  return a->pixels && b->pixels &&
         a->width == b->width && a->height == b->height;
}

static BOOL RegionEqualRows(const WindowCapture *a,const WindowCapture *b,
                            int firstRow,int lastRow)
{
  int width;
  size_t offset;
  size_t size;

  if (!CapturesSameSize(a,b) || firstRow < 0 || lastRow > a->height ||
      firstRow >= lastRow)
    return FALSE;
  width = a->width;
  offset = (size_t)firstRow * (size_t)width * 4u;
  size = (size_t)(lastRow - firstRow) * (size_t)width * 4u;
  return memcmp(a->pixels + offset,b->pixels + offset,size) == 0;
}

static BOOL RegionDiffersRows(const WindowCapture *a,const WindowCapture *b,
                              int firstRow,int lastRow)
{
  return CapturesSameSize(a,b) && !RegionEqualRows(a,b,firstRow,lastRow);
}

static BOOL WaitForChangedContent(HWND menu,const WindowCapture *before,
                                  WindowCapture *current,int firstRow,
                                  int lastRow,DWORD timeoutMs)
{
  DWORD waited = 0;

  for (;;) {
    WindowCapture capture;
    if (CaptureWindow(menu,&capture)) {
      if (RegionDiffersRows(&capture,before,firstRow,lastRow)) {
        FreeCapture(current);
        *current = capture;
        return TRUE;
      }
      FreeCapture(&capture);
    }
    if (waited >= timeoutMs)
      return FALSE;
    Sleep(50);
    waited += 50;
  }
}

static BOOL WaitForRestoredContent(HWND menu,const WindowCapture *before,
                                   WindowCapture *current,int firstRow,
                                   int lastRow,DWORD timeoutMs)
{
  DWORD waited = 0;

  for (;;) {
    WindowCapture capture;
    if (CaptureWindow(menu,&capture)) {
      if (RegionEqualRows(&capture,before,firstRow,lastRow)) {
        FreeCapture(current);
        *current = capture;
        return TRUE;
      }
      FreeCapture(&capture);
    }
    if (waited >= timeoutMs)
      return FALSE;
    Sleep(50);
    waited += 50;
  }
}

static BOOL ActivateWindow(HWND window)
{
  HWND foreground = GetForegroundWindow();
  DWORD currentThread = GetCurrentThreadId();
  DWORD foregroundThread = foreground
    ? GetWindowThreadProcessId(foreground,NULL)
    : 0;
  BOOL attached = FALSE;
  int waited;

  if (foregroundThread && foregroundThread != currentThread)
    attached = AttachThreadInput(currentThread,foregroundThread,TRUE);
  ShowWindow(window,SW_SHOW);
  BringWindowToTop(window);
  SetForegroundWindow(window);
  if (attached)
    AttachThreadInput(currentThread,foregroundThread,FALSE);

  for (waited = 0; waited < 1000; waited += 50) {
    if (GetForegroundWindow() == window)
      return TRUE;
    Sleep(50);
  }
  return FALSE;
}

static BOOL SendMouseWheel(int delta)
{
  INPUT input;

  ZeroMemory(&input,sizeof(input));
  input.type = INPUT_MOUSE;
  input.mi.dwFlags = MOUSEEVENTF_WHEEL;
  input.mi.mouseData = (DWORD)delta;
  return SendInput(1,&input,sizeof(input)) == 1;
}

static BOOL OpenSettingsMenu(HWND main,DWORD pid,HWND *menu)
{
  if (!PostMessageW(main,WM_SYSCOMMAND,SC_KEYMENU,(LPARAM)L's'))
    return FALSE;
  *menu = WaitForPopup(pid,3000);
  return *menu != NULL;
}

static void CloseMenu(HWND main,HWND menu)
{
  if (menu) {
    PostMessageW(menu,WM_KEYDOWN,VK_ESCAPE,0);
    PostMessageW(menu,WM_KEYUP,VK_ESCAPE,0);
  }
  PostMessageW(main,WM_CANCELMODE,0,0);
}

static BOOL RunScrolledScenario(const WCHAR *folder,const WCHAR *executable,
                                BOOL scrollEnabled,int enabledHeight,
                                int *menuHeight,BOOL ok)
{
  PROCESS_INFORMATION process;
  HWND main = NULL;
  HWND editor = NULL;
  HWND menu = NULL;
  RECT rect;
  POINT point;
  LPARAM pointParam;
  WindowCapture before;
  WindowCapture down;
  WindowCapture up;
  POINT savedCursor;
  int topRow;

  ZeroMemory(&before,sizeof(before));
  ZeroMemory(&down,sizeof(down));
  ZeroMemory(&up,sizeof(up));

  if (!ItStartTestApplication(folder,executable,L"-n",&process,&main,&editor)) {
    wprintf(L"FAIL: application did not start\n");
    return FALSE;
  }

  GetCursorPos(&savedCursor);
  SetCursorPos(0,0);
  Sleep(100);

  ok &= Expect(OpenSettingsMenu(main,process.dwProcessId,&menu),
               L"Settings menu opens");
  if (!menu) {
    CloseMenu(main,menu);
    SetCursorPos(savedCursor.x,savedCursor.y);
    ItCloseApplicationDiscard(&process,main);
    return FALSE;
  }

  Sleep(200);
  ok &= Expect(CaptureWindow(menu,&before),
               L"Settings menu window can be captured");
  if (!ok || !GetWindowRect(menu,&rect)) {
    FreeCapture(&before);
    CloseMenu(main,menu);
    SetCursorPos(savedCursor.x,savedCursor.y);
    ItCloseApplicationDiscard(&process,main);
    return FALSE;
  }

  if (menuHeight != NULL)
    *menuHeight = before.height;
  point.x = (rect.left + rect.right) / 2;
  point.y = (rect.top + rect.bottom) / 2;
  pointParam = MAKELPARAM((short)point.x,(short)point.y);
  topRow = before.height / 4;

  if (scrollEnabled) {
    PostMessageW(main,WM_MOUSEWHEEL,
                 MAKEWPARAM(0,(WORD)(-WHEEL_DELTA)),pointParam);
    ok &= Expect(WaitForChangedContent(menu,&before,&down,topRow,2000),
                 L"mouse wheel scrolls the capped Settings menu");
    PostMessageW(main,WM_MOUSEWHEEL,
                 MAKEWPARAM(0,(WORD)WHEEL_DELTA),pointParam);
    ok &= Expect(WaitForRestoredContent(menu,&before,&up,topRow,2000),
                 L"mouse wheel scrolls the capped Settings menu back");
  }
  else if (before.height > enabledHeight) {
    // The natural menu is taller than the opt-in cap, so Windows itself may
    // scroll it on a small display. The disabled setting must leave it uncapped.
    ok &= Expect(before.height > enabledHeight,
                 L"Settings menu is not capped when ScrollMenus is off");
  }
  else {
    PostMessageW(main,WM_MOUSEWHEEL,
                 MAKEWPARAM(0,(WORD)(-WHEEL_DELTA)),pointParam);
    Sleep(300);
    ok &= Expect(!WaitForChangedContent(menu,&before,&down,topRow,300),
                 L"mouse wheel does not scroll the menu when ScrollMenus is off");
  }

  FreeCapture(&before);
  FreeCapture(&down);
  FreeCapture(&up);

  CloseMenu(main,menu);
  Sleep(100);
  SetCursorPos(savedCursor.x,savedCursor.y);
  ok &= Expect(ItCloseApplicationDiscard(&process,main),
               L"application closes cleanly");
  return ok;
}

int wmain(void)
{
  WCHAR application[MAX_PATH];
  WCHAR folder[MAX_PATH];
  WCHAR executable[MAX_PATH_LONG];
  int enabledHeight = 0;
  BOOL ok = TRUE;

  if (!ItFindApplicationPath(application,_countof(application))) {
    wprintf(L"SKIP: application not built (set NP2_TEST_EXE to override)\n");
    return IT_EXIT_SKIP;
  }

  if (!ItCreateTestApplication(folder,_countof(folder),
        executable,_countof(executable),L"menu-scroll-wheel-enabled",
        "[notepad2]\r\n[Settings]\r\nSaveSettings=0\r\nScrollMenus=1\r\n"
        "TabWidth=2\r\n")) {
    wprintf(L"FAIL: could not prepare the test application\n");
    return 1;
  }
  ok = RunScrolledScenario(folder,executable,TRUE,0,&enabledHeight,ok);
  ItRemoveTree(folder);

  if (!ItCreateTestApplication(folder,_countof(folder),
        executable,_countof(executable),L"menu-scroll-wheel-disabled",
        "[notepad2]\r\n[Settings]\r\nSaveSettings=0\r\nScrollMenus=0\r\n"
        "TabWidth=2\r\n")) {
    wprintf(L"FAIL: could not prepare the second test application\n");
    return 1;
  }
  ok = RunScrolledScenario(folder,executable,FALSE,enabledHeight,NULL,ok);
  ItRemoveTree(folder);

  return ItFinish();
}
