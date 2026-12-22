// Small standalone Win32/Uniscribe experiment used while investigating
// right-to-left display in Notepad2-mod.
//
// It opens a WS_EX_LAYOUTRTL window and draws the same Hebrew and Arabic test
// strings twice: once with ExtTextOutW (the GDI path Scintilla's SurfaceGDI
// uses) and once with Uniscribe's ScriptStringOut. Comparing the two columns
// shows that GDI's ExtTextOutW already shapes both scripts well enough under a
// mirrored layout, so Notepad2-mod does not need an Uniscribe rendering path.
//
// Build with build.cmd, then run rtl-text.exe from the output folder.

#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <usp10.h>

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "usp10.lib")

static const WCHAR *const g_lines[] = {
  L"\u0644\u0627",
  L"\u0627\u0644\u0644\u0647",
  L"\u0645\u0631\u062D\u0628\u0627 \u0628\u0627\u0644\u0639\u0627\u0644\u0645",
  L"\u0645\u064F\u062D\u064E\u0645\u064E\u0651\u062F",
  L"\u05E9\u05B8\u05C1\u05DC\u05D5\u05B9\u05DD \u05E2\u05D5\u05B9\u05DC\u05B8\u05DD",
};

static HFONT g_font;

static void DrawOne(HDC hdc,int x,int y,const WCHAR *text,int useUniscribe)
{
  int length = (int)wcslen(text);

  if (!useUniscribe) {
    ExtTextOutW(hdc,(UINT)x,(UINT)y,0,NULL,text,(UINT)length,NULL);
  }
  else {
    SCRIPT_STRING_ANALYSIS analysis = NULL;
    SCRIPT_CONTROL control;
    SCRIPT_STATE state;
    HRESULT hr;

    ZeroMemory(&control,sizeof(control));
    ZeroMemory(&state,sizeof(state));
    hr = ScriptStringAnalyse(hdc,text,length,length * 2 + 16,-1,
                             SSA_GLYPHS | SSA_FALLBACK | SSA_LINK,
                             0,&control,&state,NULL,NULL,NULL,&analysis);
    if (SUCCEEDED(hr)) {
      ScriptStringOut(analysis,x,y,0,NULL,0,0,FALSE);
      ScriptStringFree(&analysis);
    }
  }
}

static LRESULT CALLBACK WindowProc(HWND hwnd,UINT message,WPARAM wParam,
                                   LPARAM lParam)
{
  if (message == WM_PAINT) {
    PAINTSTRUCT ps;
    HDC windowDc = BeginPaint(hwnd,&ps);
    RECT rc;
    HDC memDc;
    HBITMAP bitmap;
    HBITMAP oldBitmap;
    HBRUSH brush;
    int i;

    GetClientRect(hwnd,&rc);
    memDc = CreateCompatibleDC(windowDc);
    SetLayout(memDc,GetLayout(windowDc));
    bitmap = CreateCompatibleBitmap(windowDc,rc.right,rc.bottom);
    oldBitmap = (HBITMAP)SelectObject(memDc,bitmap);
    brush = CreateSolidBrush(RGB(255,255,255));
    FillRect(memDc,&rc,brush);
    DeleteObject(brush);

    SelectObject(memDc,g_font);
    SetBkMode(memDc,TRANSPARENT);
    SetTextColor(memDc,RGB(0,0,0));
    SetTextAlign(memDc,TA_BASELINE);

    for (i = 0; i < (int)(sizeof(g_lines) / sizeof(g_lines[0])); i++) {
      DrawOne(memDc,10,40 + i * 46,g_lines[i],0);
      DrawOne(memDc,300,40 + i * 46,g_lines[i],1);
    }

    BitBlt(windowDc,0,0,rc.right,rc.bottom,memDc,0,0,SRCCOPY);
    SelectObject(memDc,oldBitmap);
    DeleteObject(bitmap);
    DeleteDC(memDc);
    EndPaint(hwnd,&ps);
    return 0;
  }

  if (message == WM_DESTROY) {
    PostQuitMessage(0);
    return 0;
  }

  return DefWindowProcW(hwnd,message,wParam,lParam);
}

int WINAPI wWinMain(HINSTANCE instance,HINSTANCE previous,LPWSTR commandLine,
                    int showCommand)
{
  WNDCLASSW wc;
  MSG msg;

  (void)previous;
  (void)commandLine;
  (void)showCommand;

  g_font = CreateFontW(-28,0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,
                       0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
  if (g_font == NULL)
    return 1;

  ZeroMemory(&wc,sizeof(wc));
  wc.lpfnWndProc = WindowProc;
  wc.hInstance = instance;
  wc.lpszClassName = L"Notepad2RtlTextExperiment";
  wc.hCursor = LoadCursor(NULL,IDC_ARROW);
  if (!RegisterClassW(&wc))
    return 1;

  CreateWindowExW(WS_EX_LAYOUTRTL | WS_EX_TOPMOST,wc.lpszClassName,
                  L"RTL text experiment (left: ExtTextOutW, right: Uniscribe)",
                  WS_OVERLAPPEDWINDOW | WS_VISIBLE,100,100,660,380,
                  NULL,NULL,instance,NULL);

  while (GetMessageW(&msg,NULL,0,0) > 0) {
    TranslateMessage(&msg);
    DispatchMessageW(&msg);
  }

  DeleteObject(g_font);
  UnregisterClassW(wc.lpszClassName,instance);
  return 0;
}
