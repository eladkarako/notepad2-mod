// Console experiment that reports how Uniscribe measures and maps character
// positions for Latin, Hebrew and Arabic strings on a mirrored (LAYOUT_RTL)
// memory DC. Useful when checking whether a custom shaping path would be
// needed; the numbers confirmed that the GDI path used by Scintilla is enough.
//
// Build with build.cmd, then run measure-uniscribe.exe.

#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <usp10.h>
#include <stdio.h>

#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "usp10.lib")

static void MeasureString(HDC hdc,const WCHAR *text)
{
  SCRIPT_STRING_ANALYSIS analysis = NULL;
  SCRIPT_CONTROL control;
  SCRIPT_STATE state;
  int length = (int)wcslen(text);
  HRESULT hr;
  int i;

  ZeroMemory(&control,sizeof(control));
  ZeroMemory(&state,sizeof(state));
  hr = ScriptStringAnalyse(hdc,text,length,length * 2 + 16,-1,
                           SSA_GLYPHS | SSA_FALLBACK | SSA_LINK,
                           0,&control,&state,NULL,NULL,NULL,&analysis);
  wprintf(L"hr=0x%08lX text=%ls\n",(unsigned long)hr,text);
  if (FAILED(hr))
    return;

  {
    const SIZE *size = ScriptString_pSize(analysis);
    const int *outChars = ScriptString_pcOutChars(analysis);
    wprintf(L"  size=%d,%d outchars=%d\n",
            size != NULL ? (int)size->cx : -1,
            size != NULL ? (int)size->cy : -1,
            outChars != NULL ? *outChars : -1);
  }

  for (i = 0; i <= length; i++) {
    int leadingX = 0;
    int trailingX = 0;
    ScriptStringCPtoX(analysis,i,FALSE,&leadingX);
    ScriptStringCPtoX(analysis,i,TRUE,&trailingX);
    wprintf(L"  cp %d: lead=%d trail=%d\n",i,leadingX,trailingX);
  }

  ScriptStringFree(&analysis);
}

int wmain(void)
{
  HDC hdc = CreateCompatibleDC(NULL);
  HFONT font;
  int layout;

  if (hdc == NULL)
    return 1;

  font = CreateFontW(-18,0,0,0,FW_NORMAL,0,0,0,DEFAULT_CHARSET,
                     0,0,CLEARTYPE_QUALITY,0,L"Lucida Console");
  if (font == NULL) {
    DeleteDC(hdc);
    return 1;
  }

  SelectObject(hdc,font);
  SetLayout(hdc,LAYOUT_RTL);
  layout = (int)GetLayout(hdc);
  wprintf(L"layout=0x%X (LAYOUT_RTL=%s)\n",(unsigned)layout,
          (layout & LAYOUT_RTL) ? L"yes" : L"no");

  MeasureString(hdc,L"Hello");
  MeasureString(hdc,L"\u05E9\u05DC\u05D5\u05DD");
  MeasureString(hdc,L"\u0645\u0631\u062D\u0628\u0627");
  MeasureString(hdc,L"\u0645\u0631\u062D\u0628\u0627 \u0628\u0627\u0644\u0639\u0627\u0644\u0645");

  DeleteObject(font);
  DeleteDC(hdc);
  return 0;
}
