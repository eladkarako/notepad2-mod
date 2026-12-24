/******************************************************************************
*
*
* Notepad2
*
* Dialogs.c
*   Notepad2 dialog boxes implementation
*
* See README.md for more information about this source code.
* Please send me your comments to this work.
*
* See LICENSE for details about distribution and modification.
*
*                                              (c) Florian Balmer 1996-2011
*                                                  florian.balmer@gmail.com
*                                               http://www.flos-freeware.ch
*
*
******************************************************************************/
#if !defined(_WIN32_WINNT)
#define _WIN32_WINNT 0x501
#endif
#include <windows.h>
#include <commctrl.h>
#include <shlobj.h>
#include <shellapi.h>
#include <shlwapi.h>
#include <commdlg.h>
#include <stdlib.h>
#include <string.h>
#include "scintilla.h"
#include "notepad2.h"
#include "edit.h"
#include "dlapi.h"
#include "dialogs.h"
#include "helpers.h"
#include "error.h"
#include "resource.h"
#include "version.h"
#include "Worker.h"


extern HWND  hwndMain;
extern HWND  hwndEdit;
extern HINSTANCE g_hInstance;
extern BOOL bSkipUnicodeDetection;
extern BOOL bLoadASCIIasUTF8;
extern BOOL bLoadNFOasOEM;
extern int fNoFileVariables;
extern BOOL bNoEncodingTags;
extern BOOL bFixLineEndings;
extern BOOL bAutoStripBlanks;
extern WCHAR szCurFile[MAX_PATH_LONG];


//=============================================================================
//
//  MsgBox()
//
int MsgBox(int iType,UINT uIdMsg,...)
{

  WCHAR szText [1024];
  WCHAR szBuf  [1024];
  WCHAR szTitle[64];
  int iIcon = 0;
  HWND hwnd;

  if (!GetString(uIdMsg,szBuf,COUNTOF(szBuf)))
    return(0);

  wvsprintf(szText,szBuf,(LPVOID)((PUINT_PTR)&uIdMsg + 1));

  if (uIdMsg == IDS_ERR_LOADFILE || uIdMsg == IDS_ERR_SAVEFILE ||
      uIdMsg == IDS_CREATEINI_FAIL || uIdMsg == IDS_WRITEINI_FAIL ||
      uIdMsg == IDS_EXPORT_FAIL) {
    WCHAR szCause[1024];

    // Errors are captured by the failing operation, so an unrelated failure
    // is never appended to this message. Err_Describe() falls back to the
    // numeric code when FormatMessage() has no text for it.
    if (Err_Describe(szCause,COUNTOF(szCause))) {
      StrCatBuff(szText,L"\n",COUNTOF(szText));
      StrCatBuff(szText,szCause,COUNTOF(szText));
    }
  }

  GetString(IDS_APPTITLE,szTitle,COUNTOF(szTitle));

  switch (iType) {
    case MBINFO: iIcon = MB_ICONINFORMATION; break;
    case MBWARN: iIcon = MB_ICONEXCLAMATION; break;
    case MBYESNO: iIcon = MB_ICONEXCLAMATION | MB_YESNO; break;
    case MBYESNOCANCEL: iIcon = MB_ICONEXCLAMATION | MB_YESNOCANCEL; break;
    case MBYESNOWARN: iIcon = MB_ICONEXCLAMATION | MB_YESNO; break;
    case MBOKCANCEL: iIcon = MB_ICONEXCLAMATION | MB_OKCANCEL; break;
  }

  if (!(hwnd = GetFocus()))
    hwnd = hwndMain;

  return MessageBoxEx(hwnd,
           szText,szTitle,
           MB_SETFOREGROUND | iIcon,
           MAKELANGID(LANG_NEUTRAL,SUBLANG_DEFAULT));

}


//=============================================================================
//
//  CmdLineHelpDlgProc()
//
static INT_PTR CALLBACK CmdLineHelpDlgProc(HWND hwnd,UINT umsg,WPARAM wParam,LPARAM lParam)
{
  switch (umsg) {
    case WM_INITDIALOG:
      {
        WCHAR szText[8192];
        WCHAR szDisplay[8192];
        int i;
        int j = 0;
        szText[0] = L'\0';
        GetString(IDS_CMDLINEHELP,szText,COUNTOF(szText));
        for (i = 0; szText[i] != L'\0' && j < COUNTOF(szDisplay) - 2; i++) {
          if (szText[i] == L'\n' && (i == 0 || szText[i-1] != L'\r'))
            szDisplay[j++] = L'\r';
          szDisplay[j++] = szText[i];
        }
        szDisplay[j] = L'\0';
        SetDlgItemText(hwnd,IDC_CMDLINEHELPTEXT,szDisplay);
        SendDlgItemMessage(hwnd,IDC_CMDLINEHELPTEXT,WM_SETFONT,
                           (WPARAM)GetStockObject(ANSI_FIXED_FONT),TRUE);
        SendDlgItemMessage(hwnd,IDC_CMDLINEHELPTEXT,EM_SETSEL,0,0);
        CenterDlgInParent(hwnd);
      }
      return TRUE;

    case WM_COMMAND:
      switch (LOWORD(wParam)) {
        case IDC_CMDLINEHELPCOPY:
          SendDlgItemMessage(hwnd,IDC_CMDLINEHELPTEXT,EM_SETSEL,0,-1);
          SendDlgItemMessage(hwnd,IDC_CMDLINEHELPTEXT,WM_COPY,0,0);
          SendDlgItemMessage(hwnd,IDC_CMDLINEHELPTEXT,EM_SETSEL,0,0);
          return TRUE;
        case IDOK:
        case IDCANCEL:
          EndDialog(hwnd,IDOK);
          return TRUE;
      }
      return FALSE;

    case WM_CLOSE:
      EndDialog(hwnd,IDOK);
      return TRUE;
  }
  return FALSE;
}


//=============================================================================
//
//  DisplayCmdLineHelp()
//
void DisplayCmdLineHelp(HWND hwnd)
{
  ThemedDialogBox(g_hInstance,MAKEINTRESOURCE(IDD_CMDLINEHELP),
                  hwnd,CmdLineHelpDlgProc);
}


//=============================================================================
//
//  BFFCallBack()
//
int CALLBACK BFFCallBack(HWND hwnd,UINT umsg,LPARAM lParam,LPARAM lpData)
{
  if (umsg == BFFM_INITIALIZED)
    SendMessage(hwnd,BFFM_SETSELECTION,TRUE,lpData);

  return(0);

  lParam;
}


//=============================================================================
//
//  GetDirectory()
//
BOOL GetDirectory(HWND hwndParent,int iTitle,LPWSTR pszFolder,LPCWSTR pszBase,BOOL bNewDialogStyle)
{

  BROWSEINFO bi;
  LPITEMIDLIST pidl;
  WCHAR szTitle[256];
  WCHAR szBase[MAX_PATH_LONG];
  BOOL fOk = FALSE;

  lstrcpy(szTitle,L"");
  GetString(iTitle,szTitle,COUNTOF(szTitle));

  if (!pszBase || !*pszBase)
    GetCurrentDirectory(COUNTOF(szBase),szBase);
  else
    lstrcpyn(szBase,pszBase,COUNTOF(szBase));

  bi.hwndOwner = hwndParent;
  bi.pidlRoot = NULL;
  bi.pszDisplayName = pszFolder;
  bi.lpszTitle = szTitle;
  bi.ulFlags = BIF_RETURNONLYFSDIRS;
  if (bNewDialogStyle)
    bi.ulFlags |= BIF_NEWDIALOGSTYLE;
  bi.lpfn = &BFFCallBack;
  bi.lParam = (LPARAM)szBase;
  bi.iImage = 0;

  pidl = SHBrowseForFolder(&bi);
  if (pidl) {
    SHGetPathFromIDList(pidl,pszFolder);
    CoTaskMemFree(pidl);
    fOk = TRUE;
  }

  return fOk;

}


//=============================================================================
//
//  Snake - tiny About easter egg
//
#define GAME_SNAKE_MAX 1024
#define GAME_CELL_SIZE 14
#define GAME_TIMER_ID 1
#define GAME_TIMER_MS 130
#define WM_GAMEFOCUS (WM_APP + 0x474D)
#define GAME_FIELD_CLASS L"Notepad2SnakeField"
#define GAME_HINT_START L"Arrow keys or WASD to move. Eat the food!"
#define GAME_HINT_OVER L"Game over! Press Space or Enter to restart."

static HWND g_hwndGameField = NULL;
static int g_iGameCellSize;
static int g_iGameCols;
static int g_iGameRows;
static int g_iGameOriginX;
static int g_iGameOriginY;
static POINT g_ptGameSnake[GAME_SNAKE_MAX];
static int g_iGameSnakeLength;
static int g_iGameDirX;
static int g_iGameDirY;
static int g_iGameNextDirX;
static int g_iGameNextDirY;
static POINT g_ptGameFood;
static int g_iGameScore;
static BOOL g_bGameOver;
static BOOL g_bGameWon;

static void GameUpdateScore(HWND hwnd)
{
  WCHAR scoreText[32];
  wsprintf(scoreText,L"Score: %d",g_iGameScore);
  SetDlgItemText(hwnd,IDC_GAMESCORE,scoreText);
}

static void GamePlaceFood(void)
{
  int attempts;
  int maxAttempts = g_iGameCols * g_iGameRows * 4 + 16;

  g_ptGameFood.x = 0;
  g_ptGameFood.y = 0;
  for (attempts = 0; attempts < maxAttempts; attempts++) {
    int x = rand() % g_iGameCols;
    int y = rand() % g_iGameRows;
    int i;
    BOOL bOccupied = FALSE;

    for (i = 0; i < g_iGameSnakeLength; i++) {
      if (g_ptGameSnake[i].x == x && g_ptGameSnake[i].y == y) {
        bOccupied = TRUE;
        break;
      }
    }
    if (!bOccupied) {
      g_ptGameFood.x = x;
      g_ptGameFood.y = y;
      return;
    }
  }

  // No free cell left: the snake fills the field.
  g_bGameWon = TRUE;
}

static void GameReset(HWND hwnd)
{
  int x = g_iGameCols / 2;
  int y = g_iGameRows / 2;
  int i;

  g_iGameSnakeLength = 3;
  for (i = 0; i < g_iGameSnakeLength; i++) {
    g_ptGameSnake[i].x = x - i;
    g_ptGameSnake[i].y = y;
  }
  g_iGameDirX = 1;
  g_iGameDirY = 0;
  g_iGameNextDirX = 1;
  g_iGameNextDirY = 0;
  g_iGameScore = 0;
  g_bGameOver = FALSE;
  g_bGameWon = FALSE;
  GamePlaceFood();
  GameUpdateScore(hwnd);
  SetDlgItemText(hwnd,IDC_GAMEHINT,GAME_HINT_START);
  KillTimer(hwnd,GAME_TIMER_ID);
  SetTimer(hwnd,GAME_TIMER_ID,GAME_TIMER_MS,NULL);
  if (g_hwndGameField != NULL)
    InvalidateRect(g_hwndGameField,NULL,FALSE);
}

static void GameStep(HWND hwnd)
{
  POINT newHead;
  BOOL bEating;
  int i;

  if (g_bGameOver || g_bGameWon)
    return;

  g_iGameDirX = g_iGameNextDirX;
  g_iGameDirY = g_iGameNextDirY;

  newHead.x = g_ptGameSnake[0].x + g_iGameDirX;
  newHead.y = g_ptGameSnake[0].y + g_iGameDirY;

  if (newHead.x < 0 || newHead.x >= g_iGameCols ||
      newHead.y < 0 || newHead.y >= g_iGameRows) {
    g_bGameOver = TRUE;
    KillTimer(hwnd,GAME_TIMER_ID);
    SetDlgItemText(hwnd,IDC_GAMEHINT,GAME_HINT_OVER);
    return;
  }

  bEating = (newHead.x == g_ptGameFood.x && newHead.y == g_ptGameFood.y);
  for (i = 0; i < g_iGameSnakeLength - (bEating ? 0 : 1); i++) {
    if (g_ptGameSnake[i].x == newHead.x &&
        g_ptGameSnake[i].y == newHead.y) {
      g_bGameOver = TRUE;
      KillTimer(hwnd,GAME_TIMER_ID);
      SetDlgItemText(hwnd,IDC_GAMEHINT,GAME_HINT_OVER);
      return;
    }
  }

  if (bEating) {
    if (g_iGameSnakeLength < GAME_SNAKE_MAX) {
      for (i = g_iGameSnakeLength; i > 0; i--)
        g_ptGameSnake[i] = g_ptGameSnake[i-1];
      g_iGameSnakeLength++;
    }
    else {
      for (i = g_iGameSnakeLength - 1; i > 0; i--)
        g_ptGameSnake[i] = g_ptGameSnake[i-1];
    }
    g_ptGameSnake[0] = newHead;
    g_iGameScore++;
    GameUpdateScore(hwnd);
    if (g_iGameSnakeLength >= g_iGameCols * g_iGameRows) {
      g_bGameWon = TRUE;
      KillTimer(hwnd,GAME_TIMER_ID);
      SetDlgItemText(hwnd,IDC_GAMEHINT,L"You win! Press Space or Enter to restart.");
      return;
    }
    GamePlaceFood();
    if (g_bGameWon) {
      KillTimer(hwnd,GAME_TIMER_ID);
      SetDlgItemText(hwnd,IDC_GAMEHINT,L"You win! Press Space or Enter to restart.");
      return;
    }
  }
  else {
    for (i = g_iGameSnakeLength - 1; i > 0; i--)
      g_ptGameSnake[i] = g_ptGameSnake[i-1];
    g_ptGameSnake[0] = newHead;
  }
}

static void GameHandleKey(HWND hwnd,WPARAM wParam)
{
  BOOL bRestart = (wParam == VK_SPACE || wParam == VK_RETURN);

  if (wParam == VK_ESCAPE) {
    EndDialog(hwnd,IDOK);
    return;
  }
  if (bRestart && (g_bGameOver || g_bGameWon)) {
    GameReset(hwnd);
    return;
  }
  if (!g_bGameOver && !g_bGameWon) {
    switch (wParam) {
      case VK_LEFT:
      case L'A':
        if (g_iGameDirX != 1) { g_iGameNextDirX = -1; g_iGameNextDirY = 0; }
        break;
      case VK_RIGHT:
      case L'D':
        if (g_iGameDirX != -1) { g_iGameNextDirX = 1; g_iGameNextDirY = 0; }
        break;
      case VK_UP:
      case L'W':
        if (g_iGameDirY != 1) { g_iGameNextDirX = 0; g_iGameNextDirY = -1; }
        break;
      case VK_DOWN:
      case L'S':
        if (g_iGameDirY != -1) { g_iGameNextDirX = 0; g_iGameNextDirY = 1; }
        break;
    }
  }
}

static LRESULT CALLBACK GameFieldProc(HWND hwnd,UINT umsg,WPARAM wParam,LPARAM lParam)
{
  switch (umsg) {
    case WM_GETDLGCODE:
      return DLGC_WANTARROWS | DLGC_WANTCHARS | DLGC_WANTALLKEYS;

    case WM_KEYDOWN:
      GameHandleKey(GetParent(hwnd),wParam);
      return 0;

    case WM_CHAR:
      return 0;

    case WM_LBUTTONDOWN:
      SetFocus(hwnd);
      return 0;

    case WM_PAINT:
      {
        PAINTSTRUCT ps;
        HDC hdc;
        HBRUSH hbr;
        RECT rc;
        RECT rcClient;
        int i;

        hdc = BeginPaint(hwnd,&ps);
        if (hdc != NULL) {
          GetClientRect(hwnd,&rcClient);
          hbr = CreateSolidBrush(GetSysColor(COLOR_WINDOW));
          if (hbr != NULL) {
            FillRect(hdc,&rcClient,hbr);
            DeleteObject(hbr);
          }
          FrameRect(hdc,&rcClient,(HBRUSH)GetStockObject(GRAY_BRUSH));

          SetRect(&rc,
            g_iGameOriginX + g_ptGameFood.x * g_iGameCellSize + 2,
            g_iGameOriginY + g_ptGameFood.y * g_iGameCellSize + 2,
            g_iGameOriginX + (g_ptGameFood.x + 1) * g_iGameCellSize - 2,
            g_iGameOriginY + (g_ptGameFood.y + 1) * g_iGameCellSize - 2);
          hbr = CreateSolidBrush(RGB(200,48,48));
          if (hbr != NULL) {
            SelectObject(hdc,hbr);
            Ellipse(hdc,rc.left,rc.top,rc.right,rc.bottom);
            DeleteObject(hbr);
          }

          for (i = g_iGameSnakeLength - 1; i >= 0; i--) {
            SetRect(&rc,
              g_iGameOriginX + g_ptGameSnake[i].x * g_iGameCellSize + 1,
              g_iGameOriginY + g_ptGameSnake[i].y * g_iGameCellSize + 1,
              g_iGameOriginX + (g_ptGameSnake[i].x + 1) * g_iGameCellSize - 1,
              g_iGameOriginY + (g_ptGameSnake[i].y + 1) * g_iGameCellSize - 1);
            hbr = CreateSolidBrush(i == 0 ? RGB(32,128,48) : RGB(72,168,88));
            if (hbr != NULL) {
              FillRect(hdc,&rc,hbr);
              DeleteObject(hbr);
            }
          }
        }
        EndPaint(hwnd,&ps);
      }
      return 0;
  }
  return DefWindowProcW(hwnd,umsg,wParam,lParam);
}

static BOOL RegisterGameFieldClass(void)
{
  static BOOL bRegistered = FALSE;
  WNDCLASSEXW wc;

  if (bRegistered)
    return TRUE;
  memset(&wc,0,sizeof(wc));
  wc.cbSize = sizeof(wc);
  wc.lpfnWndProc = GameFieldProc;
  wc.hInstance = g_hInstance;
  wc.hCursor = LoadCursor(NULL,IDC_ARROW);
  wc.lpszClassName = GAME_FIELD_CLASS;
  bRegistered = (RegisterClassExW(&wc) != 0);
  return bRegistered;
}

static INT_PTR CALLBACK GameDlgProc(HWND hwnd,UINT umsg,WPARAM wParam,LPARAM lParam)
{
  switch (umsg) {
    case WM_INITDIALOG:
      {
        RECT rcHint;
        RECT rcButton;
        RECT rcClient;
        RECT rcField;
        int fieldWidth;
        int fieldHeight;
        int cell = GAME_CELL_SIZE;

        srand(GetTickCount());

        GetClientRect(hwnd,&rcClient);
        GetWindowRect(GetDlgItem(hwnd,IDC_GAMEHINT),&rcHint);
        MapWindowPoints(NULL,hwnd,(LPPOINT)&rcHint,2);
        GetWindowRect(GetDlgItem(hwnd,IDCANCEL),&rcButton);
        MapWindowPoints(NULL,hwnd,(LPPOINT)&rcButton,2);

        rcField.left = 10;
        rcField.right = rcClient.right - 10;
        rcField.top = rcHint.bottom + 8;
        rcField.bottom = rcButton.top - 8;
        if (rcField.bottom <= rcField.top + 16) {
          rcField.top = rcHint.bottom + 2;
          rcField.bottom = rcButton.top - 2;
        }
        if (rcField.right <= rcField.left + 16) {
          rcField.left = 4;
          rcField.right = rcClient.right - 4;
        }

        fieldWidth = rcField.right - rcField.left;
        fieldHeight = rcField.bottom - rcField.top;
        if (fieldWidth < cell * 10 || fieldHeight < cell * 8)
          cell = 10;
        g_iGameCellSize = cell;
        g_iGameCols = fieldWidth / cell;
        g_iGameRows = fieldHeight / cell;
        if (g_iGameCols < 4)
          g_iGameCols = 4;
        if (g_iGameRows < 4)
          g_iGameRows = 4;
        g_iGameOriginX = (fieldWidth - g_iGameCols * cell) / 2;
        g_iGameOriginY = (fieldHeight - g_iGameRows * cell) / 2;

        if (RegisterGameFieldClass()) {
          g_hwndGameField = CreateWindowExW(0,GAME_FIELD_CLASS,NULL,
            WS_CHILD | WS_VISIBLE | WS_TABSTOP,
            rcField.left,rcField.top,rcField.right - rcField.left,
            rcField.bottom - rcField.top,
            hwnd,NULL,g_hInstance,NULL);
        }
        if (g_hwndGameField != NULL) {
          GameReset(hwnd);
          SetFocus(g_hwndGameField);
          PostMessage(hwnd,WM_GAMEFOCUS,0,0);
        }
        CenterDlgInParent(hwnd);
      }
      return TRUE;

    case WM_GAMEFOCUS:
      if (g_hwndGameField != NULL)
        SetFocus(g_hwndGameField);
      return TRUE;

    case WM_LBUTTONDOWN:
      if (g_hwndGameField != NULL)
        SetFocus(g_hwndGameField);
      return TRUE;

    case WM_GETDLGCODE:
      return DLGC_WANTARROWS | DLGC_WANTCHARS | DLGC_WANTALLKEYS;

    case WM_TIMER:
      if (wParam == GAME_TIMER_ID) {
        GameStep(hwnd);
        if (g_hwndGameField != NULL)
          InvalidateRect(g_hwndGameField,NULL,FALSE);
      }
      return TRUE;

    case WM_KEYDOWN:
      GameHandleKey(hwnd,wParam);
      return TRUE;

    case WM_COMMAND:
      if (LOWORD(wParam) == IDOK || LOWORD(wParam) == IDCANCEL)
        EndDialog(hwnd,IDOK);
      return TRUE;

    case WM_DESTROY:
      KillTimer(hwnd,GAME_TIMER_ID);
      g_hwndGameField = NULL;
      return TRUE;
  }
  return FALSE;
}


//=============================================================================
//
//  AboutAuthorOClicked()
//
static BOOL AboutAuthorOClicked(HWND hwnd)
{
  HWND hwndAuthor = GetDlgItem(hwnd,IDC_AUTHORNAME);
  WCHAR szName[64];
  int iLength;
  int iIndex;
  POINT pt;
  RECT rc;
  HDC hdc;
  HFONT hFont;
  HFONT hOldFont;
  SIZE szPrefix;
  SIZE szChar;
  BOOL bHit = FALSE;

  if (hwndAuthor == NULL)
    return FALSE;

  iLength = GetWindowTextW(hwndAuthor,szName,COUNTOF(szName));
  if (iLength <= 0)
    return FALSE;

  iIndex = iLength - 1;
  while (iIndex >= 0 && szName[iIndex] != L'o' && szName[iIndex] != L'O')
    iIndex--;
  if (iIndex < 0)
    return FALSE;

  GetCursorPos(&pt);
  ScreenToClient(hwndAuthor,&pt);
  GetClientRect(hwndAuthor,&rc);
  if (!PtInRect(&rc,pt))
    return FALSE;

  hdc = GetDC(hwndAuthor);
  if (hdc == NULL)
    return FALSE;
  hFont = (HFONT)SendMessage(hwndAuthor,WM_GETFONT,0,0);
  if (hFont == NULL)
    hFont = (HFONT)GetStockObject(DEFAULT_GUI_FONT);
  hOldFont = (HFONT)SelectObject(hdc,hFont);
  GetTextExtentPoint32W(hdc,szName,iIndex,&szPrefix);
  GetTextExtentPoint32W(hdc,szName,iIndex + 1,&szChar);
  SelectObject(hdc,hOldFont);
  ReleaseDC(hwndAuthor,hdc);

  if (pt.x >= szPrefix.cx - 1 && pt.x <= szChar.cx + 1 &&
      pt.y >= 0 && pt.y <= szChar.cy + 1)
    bHit = TRUE;

  return bHit;
}


//=============================================================================
//
//  AboutDlgProc()
//
INT_PTR CALLBACK AboutDlgProc(HWND hwnd,UINT umsg,WPARAM wParam,LPARAM lParam)
{

  static HFONT hFontTitle;

  switch(umsg)
  {
    case WM_INITDIALOG:
      {
        WCHAR wch[256];
        LOGFONT lf;

        SetDlgItemText(hwnd,IDC_VERSION,VERSION_FILEVERSION_LONG);
        SetDlgItemText(hwnd,IDC_COPYRIGHT,VERSION_LEGALCOPYRIGHT_SHORT);
        SetDlgItemText(hwnd,IDC_AUTHORNAME,VERSION_FORKAUTHORNAME);
        SetDlgItemText(hwnd,IDC_COMPILER,VERSION_COMPILER);

        if (GetDlgItem(hwnd,IDC_AUTHORLINK) == NULL) {
          SetDlgItemText(hwnd,IDC_AUTHORLINK2,VERSION_FORKREPODISPLAY);
          ShowWindow(GetDlgItem(hwnd,IDC_AUTHORLINK2),SW_SHOWNORMAL);
        }
        else {
          wsprintf(wch,L"<A>%s</A>",VERSION_FORKREPODISPLAY);
          SetDlgItemText(hwnd,IDC_AUTHORLINK,wch);
        }

        if (hFontTitle)
          DeleteObject(hFontTitle);

        if (NULL == (hFontTitle = (HFONT)SendDlgItemMessage(hwnd,IDC_VERSION,WM_GETFONT,0,0)))
          hFontTitle = GetStockObject(DEFAULT_GUI_FONT);
        GetObject(hFontTitle,sizeof(LOGFONT),&lf);
        lf.lfWeight = FW_BOLD;
        hFontTitle = CreateFontIndirect(&lf);
        SendDlgItemMessage(hwnd,IDC_VERSION,WM_SETFONT,(WPARAM)hFontTitle,TRUE);

        if (GetDlgItem(hwnd,IDC_WEBPAGE) == NULL) {
          SetDlgItemText(hwnd,IDC_WEBPAGE2,VERSION_WEBPAGEDISPLAY);
          ShowWindow(GetDlgItem(hwnd,IDC_WEBPAGE2),SW_SHOWNORMAL);
        }
        else {
          wsprintf(wch,L"<A>%s</A>",VERSION_WEBPAGEDISPLAY);
          SetDlgItemText(hwnd,IDC_WEBPAGE,wch);
        }

        if (GetDlgItem(hwnd,IDC_EMAIL) == NULL) {
          SetDlgItemText(hwnd,IDC_EMAIL2,VERSION_EMAILDISPLAY);
          ShowWindow(GetDlgItem(hwnd,IDC_EMAIL2),SW_SHOWNORMAL);
        }
        else {
          wsprintf(wch,L"<A>%s</A>",VERSION_EMAILDISPLAY);
          SetDlgItemText(hwnd,IDC_EMAIL,wch);
        }

        if (GetDlgItem(hwnd,IDC_MOD_PAGE) == NULL) {
          SetDlgItemText(hwnd,IDC_MOD_PAGE,VERSION_MODPAGEDISPLAY);
          ShowWindow(GetDlgItem(hwnd,IDC_MOD_PAGE2),SW_SHOWNORMAL);
        }
        else {
          wsprintf(wch,L"<A>%s</A>",VERSION_MODPAGEDISPLAY);
          SetDlgItemText(hwnd,IDC_MOD_PAGE,wch);
        }

        CenterDlgInParent(hwnd);
      }
      return TRUE;

    case WM_NOTIFY:
      {
        LPNMHDR pnmhdr = (LPNMHDR)lParam;
        switch (pnmhdr->code) {

          case NM_CLICK:
          case NM_RETURN:
            {
              if (pnmhdr->idFrom == IDC_WEBPAGE) {
                ShellExecute(hwnd,L"open",L"http://www.flos-freeware.ch",NULL,NULL,SW_SHOWNORMAL);
              }
              else if (pnmhdr->idFrom == IDC_EMAIL) {
                ShellExecute(hwnd,L"open",L"mailto:florian.balmer@gmail.com",NULL,NULL,SW_SHOWNORMAL);
              }
              else if (pnmhdr->idFrom == IDC_MOD_PAGE) {
                ShellExecute(hwnd,L"open",L"https://xhmikosr.github.io/notepad2-mod/",NULL,NULL,SW_SHOWNORMAL);
              }
              else if (pnmhdr->idFrom == IDC_AUTHORLINK) {
                ShellExecute(hwnd,L"open",VERSION_FORKREPOURL,NULL,NULL,SW_SHOWNORMAL);
              }
            }
            break;
        }
      }
      break;

    case WM_COMMAND:

      switch(LOWORD(wParam))
      {
        case IDC_AUTHORNAME:
          if (AboutAuthorOClicked(hwnd))
            ThemedDialogBox(g_hInstance,MAKEINTRESOURCE(IDD_GAME),hwnd,GameDlgProc);
          break;

        case IDOK:
        case IDCANCEL:
          EndDialog(hwnd,IDOK);
          break;
      }
      return TRUE;
  }
  return FALSE;
}



//=============================================================================
//
//  RunDlgProc()
//
INT_PTR CALLBACK RunDlgProc(HWND hwnd,UINT umsg,WPARAM wParam,LPARAM lParam)
{

  switch(umsg)
  {

    case WM_INITDIALOG:
      {
        MakeBitmapButton(hwnd,IDC_SEARCHEXE,g_hInstance,IDB_OPEN);

        SendDlgItemMessage(hwnd,IDC_COMMANDLINE,EM_LIMITTEXT,MAX_PATH_LONG - 1,0);
        SetDlgItemText(hwnd,IDC_COMMANDLINE,(LPCWSTR)lParam);
        SHAutoComplete(GetDlgItem(hwnd,IDC_COMMANDLINE),SHACF_FILESYSTEM);

        CenterDlgInParent(hwnd);
      }
      return TRUE;


    case WM_DESTROY:
      DeleteBitmapButton(hwnd,IDC_SEARCHEXE);
      return FALSE;


    case WM_COMMAND:

      switch(LOWORD(wParam))
      {

        case IDC_SEARCHEXE:
          {
            WCHAR szArgs[MAX_PATH_LONG];
            WCHAR szArg2[MAX_PATH_LONG];
            WCHAR szFile[MAX_PATH_LONG];
            WCHAR szFilter[256];
            OPENFILENAME ofn;
            ZeroMemory(&ofn,sizeof(OPENFILENAME));

            GetDlgItemText(hwnd,IDC_COMMANDLINE,szArgs,COUNTOF(szArgs));
            ExpandEnvironmentStringsEx(szArgs,COUNTOF(szArgs));
            ExtractFirstArgument(szArgs,szFile,szArg2);

            GetString(IDS_FILTER_EXE,szFilter,COUNTOF(szFilter));
            PrepareFilterStr(szFilter);

            ofn.lStructSize = sizeof(OPENFILENAME);
            ofn.hwndOwner = hwnd;
            ofn.lpstrFilter = szFilter;
            ofn.lpstrFile = szFile;
            ofn.nMaxFile = COUNTOF(szFile);
            ofn.Flags = OFN_FILEMUSTEXIST | OFN_HIDEREADONLY | OFN_NOCHANGEDIR | OFN_DONTADDTORECENT
                      | OFN_PATHMUSTEXIST | OFN_SHAREAWARE | OFN_NODEREFERENCELINKS;

            if (GetOpenFileName(&ofn)) {
              PathQuoteSpacesLong(szFile,COUNTOF(szFile));
              if (lstrlen(szArg2))
              {
                lstrcat(szFile,L" ");
                lstrcat(szFile,szArg2);
              }
              SetDlgItemText(hwnd,IDC_COMMANDLINE,szFile);
            }

            PostMessage(hwnd,WM_NEXTDLGCTL,1,0);
          }
          break;


        case IDC_COMMANDLINE:
          {
            BOOL bEnableOK = FALSE;
            WCHAR args[MAX_PATH_LONG];

            if (GetDlgItemText(hwnd,IDC_COMMANDLINE,args,COUNTOF(args)))
              if (ExtractFirstArgument(args,args,NULL))
                if (lstrlen(args))
                  bEnableOK = TRUE;

            EnableWindow(GetDlgItem(hwnd,IDOK),bEnableOK);
          }
          break;


        case IDOK:
          {
            WCHAR arg1[MAX_PATH_LONG];
            WCHAR arg2[MAX_PATH_LONG];
            SHELLEXECUTEINFO sei;
            WCHAR wchDirectory[MAX_PATH_LONG] = L"";

            if (GetDlgItemText(hwnd,IDC_COMMANDLINE,arg1,COUNTOF(arg1)))
            {
              BOOL bQuickExit = FALSE;

              ExpandEnvironmentStringsEx(arg1,COUNTOF(arg1));
              ExtractFirstArgument(arg1,arg1,arg2);

              if (lstrcmpi(arg1,L"notepad2") == 0 ||
                  lstrcmpi(arg1,L"notepad2.exe") == 0) {
                PathGetModuleFileName(NULL,arg1,COUNTOF(arg1));
                bQuickExit = TRUE;
              }

              if (lstrlen(szCurFile)) {
                StrCpyN(wchDirectory,szCurFile,COUNTOF(wchDirectory));
                PathRemoveFileSpecLong(wchDirectory,COUNTOF(wchDirectory));
              }

              ZeroMemory(&sei,sizeof(SHELLEXECUTEINFO));

              sei.cbSize = sizeof(SHELLEXECUTEINFO);
              sei.fMask = 0;
              sei.hwnd = hwnd;
              sei.lpVerb = NULL;
              sei.lpFile = arg1;
              sei.lpParameters = arg2;
              sei.lpDirectory = wchDirectory;
              sei.nShow = SW_SHOWNORMAL;

              if (bQuickExit) {
                sei.fMask |= /*SEE_MASK_NOZONECHECKS*/0x00800000;
                EndDialog(hwnd,IDOK);
                PathShellExecuteEx(&sei);
              }

              else {

                if (PathShellExecuteEx(&sei))
                  EndDialog(hwnd,IDOK);

                else
                  PostMessage(hwnd,WM_NEXTDLGCTL,
                    (WPARAM)(GetDlgItem(hwnd,IDC_COMMANDLINE)),1);
              }
            }
          }
          break;


        case IDCANCEL:
          EndDialog(hwnd,IDCANCEL);
          break;

      }

      return TRUE;

  }

  return FALSE;

}


//=============================================================================
//
//  RunDlg()
//
void RunDlg(HWND hwnd,LPCWSTR lpstrDefault)
{

  ThemedDialogBoxParam(g_hInstance,MAKEINTRESOURCE(IDD_RUN),
    hwnd,RunDlgProc,(LPARAM)lpstrDefault);

}


//=============================================================================
//
//  OpenWithDlgProc()
//
extern WCHAR tchOpenWithDir[MAX_PATH_LONG];
extern int  flagNoFadeHidden;

extern int cxOpenWithDlg;
extern int cyOpenWithDlg;

INT_PTR CALLBACK OpenWithDlgProc(HWND hwnd,UINT umsg,WPARAM wParam,LPARAM lParam)
{

  switch(umsg)
  {

    case WM_INITDIALOG:
      {
        LVCOLUMN lvc = { LVCF_FMT|LVCF_TEXT, LVCFMT_LEFT, 0, L"", -1, 0, 0, 0 };

        ResizeDlg_Init(hwnd,cxOpenWithDlg,cyOpenWithDlg,IDC_RESIZEGRIP3);

        SetWindowLongPtr(hwnd,DWLP_USER,(LONG_PTR)lParam);

        //SetExplorerTheme(GetDlgItem(hwnd,IDC_OPENWITHDIR));
        ListView_SetExtendedListViewStyle(GetDlgItem(hwnd,IDC_OPENWITHDIR),/*LVS_EX_FULLROWSELECT|*/LVS_EX_DOUBLEBUFFER|LVS_EX_LABELTIP);
        ListView_InsertColumn(GetDlgItem(hwnd,IDC_OPENWITHDIR),0,&lvc);
        DirList_Init(GetDlgItem(hwnd,IDC_OPENWITHDIR),NULL);
        DirList_Fill(GetDlgItem(hwnd,IDC_OPENWITHDIR),tchOpenWithDir,DL_ALLOBJECTS,NULL,FALSE,flagNoFadeHidden,DS_NAME,FALSE);
        DirList_StartIconThread(GetDlgItem(hwnd,IDC_OPENWITHDIR));
        ListView_SetItemState(GetDlgItem(hwnd,IDC_OPENWITHDIR),0,LVIS_FOCUSED,LVIS_FOCUSED);

        MakeBitmapButton(hwnd,IDC_GETOPENWITHDIR,g_hInstance,IDB_OPEN);

        CenterDlgInParent(hwnd);
      }
      return TRUE;


    case WM_DESTROY:
      DirList_Destroy(GetDlgItem(hwnd,IDC_OPENWITHDIR));
      DeleteBitmapButton(hwnd,IDC_GETOPENWITHDIR);

      ResizeDlg_Destroy(hwnd,&cxOpenWithDlg,&cyOpenWithDlg);
      return FALSE;


    case WM_DIRLISTICON:
      DirList_ApplyIcon(lParam);
      return TRUE;


    case WM_SIZE:
      {
        int dx;
        int dy;
        HDWP hdwp;

        ResizeDlg_Size(hwnd,lParam,&dx,&dy);

        hdwp = BeginDeferWindowPos(6);
        hdwp = DeferCtlPos(hdwp,hwnd,IDC_RESIZEGRIP3,dx,dy,SWP_NOSIZE);
        hdwp = DeferCtlPos(hdwp,hwnd,IDOK,dx,dy,SWP_NOSIZE);
        hdwp = DeferCtlPos(hdwp,hwnd,IDCANCEL,dx,dy,SWP_NOSIZE);
        hdwp = DeferCtlPos(hdwp,hwnd,IDC_OPENWITHDIR,dx,dy,SWP_NOMOVE);
        hdwp = DeferCtlPos(hdwp,hwnd,IDC_GETOPENWITHDIR,0,dy,SWP_NOSIZE);
        hdwp = DeferCtlPos(hdwp,hwnd,IDC_OPENWITHDESCR,0,dy,SWP_NOSIZE);
        EndDeferWindowPos(hdwp);

        ListView_SetColumnWidth(GetDlgItem(hwnd,IDC_OPENWITHDIR),0,LVSCW_AUTOSIZE_USEHEADER);
      }
      return TRUE;


    case WM_GETMINMAXINFO:
      ResizeDlg_GetMinMaxInfo(hwnd,lParam);
      return TRUE;


    case WM_NOTIFY:
      {
        LPNMHDR pnmh = (LPNMHDR)lParam;

        if (pnmh->idFrom == IDC_OPENWITHDIR)
        {
          switch(pnmh->code)
          {
            case LVN_GETDISPINFO:
              DirList_GetDispInfo(GetDlgItem(hwnd,IDC_OPENWITHDIR),lParam,flagNoFadeHidden);
              break;

            case LVN_DELETEITEM:
              DirList_DeleteItem(GetDlgItem(hwnd,IDC_OPENWITHDIR),lParam);
              break;

            case LVN_ITEMCHANGED: {
                NM_LISTVIEW *pnmlv = (NM_LISTVIEW*)lParam;
                EnableWindow(GetDlgItem(hwnd,IDOK),(pnmlv->uNewState & LVIS_SELECTED));
              }
              break;

            case NM_DBLCLK:
              if (ListView_GetSelectedCount(GetDlgItem(hwnd,IDC_OPENWITHDIR)))
                SendMessage(hwnd,WM_COMMAND,MAKELONG(IDOK,1),0);
              break;
          }
        }
      }
      return TRUE;


    case WM_COMMAND:

      switch(LOWORD(wParam))
      {

        case IDC_GETOPENWITHDIR:
          {
            if (GetDirectory(hwnd,IDS_OPENWITH,tchOpenWithDir,tchOpenWithDir,TRUE))
            {
              DirList_Fill(GetDlgItem(hwnd,IDC_OPENWITHDIR),tchOpenWithDir,DL_ALLOBJECTS,NULL,FALSE,flagNoFadeHidden,DS_NAME,FALSE);
              DirList_StartIconThread(GetDlgItem(hwnd,IDC_OPENWITHDIR));
              ListView_EnsureVisible(GetDlgItem(hwnd,IDC_OPENWITHDIR),0,FALSE);
              ListView_SetItemState(GetDlgItem(hwnd,IDC_OPENWITHDIR),0,LVIS_FOCUSED,LVIS_FOCUSED);
            }
            PostMessage(hwnd,WM_NEXTDLGCTL,(WPARAM)(GetDlgItem(hwnd,IDC_OPENWITHDIR)),1);
          }
          break;


        case IDOK: {
            LPDLITEM lpdli = (LPDLITEM)GetWindowLongPtr(hwnd,DWLP_USER);
            lpdli->mask = DLI_FILENAME | DLI_TYPE;
            lpdli->ntype = DLE_NONE;
            DirList_GetItem(GetDlgItem(hwnd,IDC_OPENWITHDIR),(-1),lpdli);

            if (lpdli->ntype != DLE_NONE)
              EndDialog(hwnd,IDOK);
            else
              MessageBeep(0);
          }
          break;


        case IDCANCEL:
          EndDialog(hwnd,IDCANCEL);
          break;

      }

      return TRUE;

  }

  return FALSE;

}


//=============================================================================
//
//  OpenWithDlg()
//
BOOL OpenWithDlg(HWND hwnd,LPCWSTR lpstrFile)
{

  DLITEM dliOpenWith;
  dliOpenWith.mask = DLI_FILENAME;

  if (IDOK == ThemedDialogBoxParam(g_hInstance,MAKEINTRESOURCE(IDD_OPENWITH),
                             hwnd,OpenWithDlgProc,(LPARAM)&dliOpenWith))
  {
    SHELLEXECUTEINFO sei;
    WCHAR szParam[MAX_PATH_LONG];
    WCHAR wchDirectory[MAX_PATH_LONG] = L"";

    if (lstrlen(szCurFile)) {
      StrCpyN(wchDirectory,szCurFile,COUNTOF(wchDirectory));
      PathRemoveFileSpecLong(wchDirectory,COUNTOF(wchDirectory));
    }

    ZeroMemory(&sei,sizeof(SHELLEXECUTEINFO));
    sei.cbSize = sizeof(SHELLEXECUTEINFO);
    sei.fMask = 0;
    sei.hwnd = hwnd;
    sei.lpVerb = NULL;
    sei.lpFile = dliOpenWith.szFileName;
    sei.lpParameters = szParam;
    sei.lpDirectory = wchDirectory;
    sei.nShow = SW_SHOWNORMAL;

    // resolve links and get short path name
    if (!(PathIsLnkFile(lpstrFile) && PathGetLnkPath(lpstrFile,szParam,COUNTOF(szParam))))
      lstrcpy(szParam,lpstrFile);
    //GetShortPathName(szParam,szParam,sizeof(WCHAR)*COUNTOF(szParam));
    PathQuoteSpacesLong(szParam,COUNTOF(szParam));

    PathShellExecuteEx(&sei);

    return(TRUE);
  }

  return(FALSE);

}


//=============================================================================
//
//  FavoritesDlgProc()
//
extern WCHAR tchFavoritesDir[MAX_PATH_LONG];
//extern int  flagNoFadeHidden;

extern int cxFavoritesDlg;
extern int cyFavoritesDlg;

INT_PTR CALLBACK FavoritesDlgProc(HWND hwnd,UINT umsg,WPARAM wParam,LPARAM lParam)
{

  static HWND hwndLV;

  switch(umsg)
  {

    case WM_INITDIALOG:
      {
        LVCOLUMN lvc = { LVCF_FMT|LVCF_TEXT, LVCFMT_LEFT, 0, L"", -1, 0, 0, 0 };

        ResizeDlg_Init(hwnd,cxFavoritesDlg,cyFavoritesDlg,IDC_RESIZEGRIP3);

        SetWindowLongPtr(hwnd,DWLP_USER,(LONG_PTR)lParam);

        //SetExplorerTheme(GetDlgItem(hwnd,IDC_FAVORITESDIR));
        ListView_SetExtendedListViewStyle(GetDlgItem(hwnd,IDC_FAVORITESDIR),/*LVS_EX_FULLROWSELECT|*/LVS_EX_DOUBLEBUFFER|LVS_EX_LABELTIP);
        ListView_InsertColumn(GetDlgItem(hwnd,IDC_FAVORITESDIR),0,&lvc);
        DirList_Init(GetDlgItem(hwnd,IDC_FAVORITESDIR),NULL);
        DirList_Fill(GetDlgItem(hwnd,IDC_FAVORITESDIR),tchFavoritesDir,DL_ALLOBJECTS,NULL,FALSE,flagNoFadeHidden,DS_NAME,FALSE);
        DirList_StartIconThread(GetDlgItem(hwnd,IDC_FAVORITESDIR));
        ListView_SetItemState(GetDlgItem(hwnd,IDC_FAVORITESDIR),0,LVIS_FOCUSED,LVIS_FOCUSED);

        MakeBitmapButton(hwnd,IDC_GETFAVORITESDIR,g_hInstance,IDB_OPEN);

        CenterDlgInParent(hwnd);
      }
      return TRUE;


    case WM_DESTROY:
      DirList_Destroy(GetDlgItem(hwnd,IDC_FAVORITESDIR));
      DeleteBitmapButton(hwnd,IDC_GETFAVORITESDIR);

      ResizeDlg_Destroy(hwnd,&cxFavoritesDlg,&cyFavoritesDlg);
      return FALSE;


    case WM_DIRLISTICON:
      DirList_ApplyIcon(lParam);
      return TRUE;


    case WM_SIZE:
      {
        int dx;
        int dy;
        HDWP hdwp;

        ResizeDlg_Size(hwnd,lParam,&dx,&dy);

        hdwp = BeginDeferWindowPos(6);
        hdwp = DeferCtlPos(hdwp,hwnd,IDC_RESIZEGRIP3,dx,dy,SWP_NOSIZE);
        hdwp = DeferCtlPos(hdwp,hwnd,IDOK,dx,dy,SWP_NOSIZE);
        hdwp = DeferCtlPos(hdwp,hwnd,IDCANCEL,dx,dy,SWP_NOSIZE);
        hdwp = DeferCtlPos(hdwp,hwnd,IDC_FAVORITESDIR,dx,dy,SWP_NOMOVE);
        hdwp = DeferCtlPos(hdwp,hwnd,IDC_GETFAVORITESDIR,0,dy,SWP_NOSIZE);
        hdwp = DeferCtlPos(hdwp,hwnd,IDC_FAVORITESDESCR,0,dy,SWP_NOSIZE);
        EndDeferWindowPos(hdwp);
        ListView_SetColumnWidth(GetDlgItem(hwnd,IDC_FAVORITESDIR),0,LVSCW_AUTOSIZE_USEHEADER);
      }
      return TRUE;


    case WM_GETMINMAXINFO:
      ResizeDlg_GetMinMaxInfo(hwnd,lParam);
      return TRUE;


    case WM_NOTIFY:
      {
        LPNMHDR pnmh = (LPNMHDR)lParam;

        if (pnmh->idFrom == IDC_FAVORITESDIR)
        {
          switch(pnmh->code)
          {
            case LVN_GETDISPINFO:
              DirList_GetDispInfo(GetDlgItem(hwnd,IDC_OPENWITHDIR),lParam,flagNoFadeHidden);
              break;

            case LVN_DELETEITEM:
              DirList_DeleteItem(GetDlgItem(hwnd,IDC_FAVORITESDIR),lParam);
              break;

            case LVN_ITEMCHANGED: {
                NM_LISTVIEW *pnmlv = (NM_LISTVIEW*)lParam;
                EnableWindow(GetDlgItem(hwnd,IDOK),(pnmlv->uNewState & LVIS_SELECTED));
              }
              break;

            case NM_DBLCLK:
              if (ListView_GetSelectedCount(GetDlgItem(hwnd,IDC_FAVORITESDIR)))
                SendMessage(hwnd,WM_COMMAND,MAKELONG(IDOK,1),0);
              break;
          }
        }
      }
      return TRUE;


    case WM_COMMAND:

      switch(LOWORD(wParam))
      {

        case IDC_GETFAVORITESDIR:
          {
            if (GetDirectory(hwnd,IDS_FAVORITES,tchFavoritesDir,tchFavoritesDir,TRUE))
            {
              DirList_Fill(GetDlgItem(hwnd,IDC_FAVORITESDIR),tchFavoritesDir,DL_ALLOBJECTS,NULL,FALSE,flagNoFadeHidden,DS_NAME,FALSE);
              DirList_StartIconThread(GetDlgItem(hwnd,IDC_FAVORITESDIR));
              ListView_EnsureVisible(GetDlgItem(hwnd,IDC_FAVORITESDIR),0,FALSE);
              ListView_SetItemState(GetDlgItem(hwnd,IDC_FAVORITESDIR),0,LVIS_FOCUSED,LVIS_FOCUSED);
            }
            PostMessage(hwnd,WM_NEXTDLGCTL,(WPARAM)(GetDlgItem(hwnd,IDC_FAVORITESDIR)),1);
          }
          break;


        case IDOK: {
            LPDLITEM lpdli = (LPDLITEM)GetWindowLongPtr(hwnd,DWLP_USER);
            lpdli->mask = DLI_FILENAME | DLI_TYPE;
            lpdli->ntype = DLE_NONE;
            DirList_GetItem(GetDlgItem(hwnd,IDC_FAVORITESDIR),(-1),lpdli);

            if (lpdli->ntype != DLE_NONE)
              EndDialog(hwnd,IDOK);
            else
              MessageBeep(0);
          }
          break;


        case IDCANCEL:
          EndDialog(hwnd,IDCANCEL);
          break;

      }

      return TRUE;

  }

  return FALSE;

}


//=============================================================================
//
//  FavoritesDlg()
//
BOOL FavoritesDlg(HWND hwnd,LPWSTR lpstrFile)
{

  DLITEM dliFavorite;
  dliFavorite.mask = DLI_FILENAME;

  if (IDOK == ThemedDialogBoxParam(g_hInstance,MAKEINTRESOURCE(IDD_FAVORITES),
                             hwnd,FavoritesDlgProc,(LPARAM)&dliFavorite))
  {
    lstrcpyn(lpstrFile,dliFavorite.szFileName,MAX_PATH_LONG);
    return(TRUE);
  }

  return(FALSE);

}


//=============================================================================
//
//  AddToFavDlgProc()
//
//  Controls: 100 Edit
//
INT_PTR CALLBACK AddToFavDlgProc(HWND hwnd,UINT umsg,WPARAM wParam,LPARAM lParam)
{

  switch(umsg)
  {

    WCHAR *pszName;

    case WM_INITDIALOG:
      pszName = (LPWSTR)lParam;
      SetWindowLongPtr(hwnd,DWLP_USER,(LONG_PTR)pszName);

      SendDlgItemMessage(hwnd,100,EM_LIMITTEXT,MAX_PATH_LONG-1,0);
      SetDlgItemText(hwnd,100,pszName);

      CenterDlgInParent(hwnd);
      return TRUE;


    case WM_COMMAND:

      switch(LOWORD(wParam))
      {

        case 100:
            EnableWindow(GetDlgItem(hwnd,IDOK),
              GetWindowTextLength(GetDlgItem(hwnd,100)));
          break;


        case IDOK:
          pszName = (LPWSTR)GetWindowLongPtr(hwnd,DWLP_USER);
          GetDlgItemText(hwnd,100,pszName,
            MAX_PATH_LONG-1);
          EndDialog(hwnd,IDOK);
          break;


        case IDCANCEL:
          EndDialog(hwnd,IDCANCEL);
          break;

      }

      return TRUE;

  }

  return FALSE;

}


//=============================================================================
//
//  AddToFavDlg()
//
BOOL AddToFavDlg(HWND hwnd,LPCWSTR lpszName,LPCWSTR lpszTarget)
{

  INT_PTR iResult;

  WCHAR pszName[MAX_PATH_LONG];
  lstrcpyn(pszName,lpszName,COUNTOF(pszName));

  iResult = ThemedDialogBoxParam(
              g_hInstance,
              MAKEINTRESOURCE(IDD_ADDTOFAV),
              hwnd,
              AddToFavDlgProc,(LPARAM)pszName);

  if (iResult == IDOK)
  {
    if (!PathCreateFavLnk(pszName,lpszTarget,tchFavoritesDir)) {
      MsgBox(MBWARN,IDS_FAV_FAILURE);
      return FALSE;
    }

    else {
      MsgBox(MBINFO,IDS_FAV_SUCCESS);
      return TRUE;
    }
  }

  else
    return FALSE;

}


//=============================================================================
//
//  FileMRUDlgProc()
//
//
extern LPMRULIST pFileMRU;
extern BOOL bSaveRecentFiles;
extern int  cxFileMRUDlg;
extern int  cyFileMRUDlg;
extern int  flagNoFadeHidden;

// Recent-file icons are extracted on the shared worker pool and applied to
// the list view on the UI thread; the previous implementation updated the
// control from the worker thread itself. A job holds one reference for the
// dialog and one for the worker, so the dialog can cancel and replace a job
// without racing the worker.

#define WM_FILEMRUICON (WM_APP + 0x4D52)

typedef struct tagFileMRUIconJob
{
  LONG cRefs;
  LONG volatile bCancel;
  HWND hwndDlg;
  UINT uId;
  int  bNoFadeHidden;
  int  cItems;
  WCHAR *pszPaths;          // cItems strings of MAX_PATH_LONG characters
} FILEMRUIICONJOB, *LPFILEMRUIICONJOB;

typedef struct tagFileMRUIconResult
{
  UINT uId;
  int  iItem;
  int  iImage;
  UINT stateMask;
  UINT state;
} FILEMRUIICONRESULT, *LPFILEMRUIICONRESULT;

static LONG g_uFileMRUIconJobId = 0;
static const WCHAR *pFileMRUIconJobProp = L"FileMRUIconJob";

static void FileMRUIconJob_Release(LPFILEMRUIICONJOB pJob)
{
  if (InterlockedDecrement(&pJob->cRefs) == 0) {
    HeapFree(GetProcessHeap(),0,pJob->pszPaths);
    HeapFree(GetProcessHeap(),0,pJob);
  }
}

static void FileMRUIconThread(void *pvContext)
{
  LPFILEMRUIICONJOB pJob = (LPFILEMRUIICONJOB)pvContext;
  int iItem;

  CoInitializeEx(NULL,COINIT_APARTMENTTHREADED);

  for (iItem = 0; iItem < pJob->cItems; iItem++) {
    LPCWSTR pszPath = pJob->pszPaths + (size_t)iItem * MAX_PATH_LONG;
    LPFILEMRUIICONRESULT pResult;
    SHFILEINFO shfi;
    DWORD dwFlags = SHGFI_SMALLICON | SHGFI_SYSICONINDEX | SHGFI_ATTRIBUTES | SHGFI_ATTR_SPECIFIED;
    DWORD dwAttr = 0;

    if (InterlockedCompareExchange(&pJob->bCancel,0,0) != 0)
      break;

    if (PathIsUNC(pszPath) || !PathFileExistsLong(pszPath)) {
      dwFlags |= SHGFI_USEFILEATTRIBUTES;
      dwAttr = FILE_ATTRIBUTE_NORMAL;
      shfi.dwAttributes = 0;
      SHGetFileInfo(PathFindFileName(pszPath),dwAttr,&shfi,sizeof(SHFILEINFO),dwFlags);
    }
    else {
      shfi.dwAttributes = SFGAO_LINK | SFGAO_SHARE;
      SHGetFileInfo(pszPath,dwAttr,&shfi,sizeof(SHFILEINFO),dwFlags);
    }

    pResult = (LPFILEMRUIICONRESULT)HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,
        sizeof(FILEMRUIICONRESULT));
    if (pResult == NULL)
      continue;

    pResult->uId = pJob->uId;
    pResult->iItem = iItem;
    pResult->iImage = shfi.iIcon;

    if (shfi.dwAttributes & SFGAO_LINK) {
      pResult->stateMask |= LVIS_OVERLAYMASK;
      pResult->state |= INDEXTOOVERLAYMASK(2);
    }

    if (shfi.dwAttributes & SFGAO_SHARE) {
      pResult->stateMask |= LVIS_OVERLAYMASK;
      pResult->state |= INDEXTOOVERLAYMASK(1);
    }

    if (!pJob->bNoFadeHidden) {
      if (PathIsUNC(pszPath))
        dwAttr = FILE_ATTRIBUTE_NORMAL;
      else
        dwAttr = PathGetFileAttributes(pszPath);

      if (dwAttr != INVALID_FILE_ATTRIBUTES &&
          dwAttr & (FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM)) {
        pResult->stateMask |= LVIS_CUT;
        pResult->state |= LVIS_CUT;
      }
    }

    if (!PostMessage(pJob->hwndDlg,WM_FILEMRUICON,0,(LPARAM)pResult))
      HeapFree(GetProcessHeap(),0,pResult);
  }

  CoUninitialize();
  FileMRUIconJob_Release(pJob);
}

// Cancels the running job, if any, without waiting for the worker.
static void FileMRUIcon_Cancel(HWND hwndDlg)
{
  LPFILEMRUIICONJOB pJob = (LPFILEMRUIICONJOB)GetProp(hwndDlg,pFileMRUIconJobProp);
  if (pJob != NULL) {
    RemoveProp(hwndDlg,pFileMRUIconJobProp);
    InterlockedExchange(&pJob->bCancel,1);
    FileMRUIconJob_Release(pJob);
  }
}

static void FileMRUIcon_Start(HWND hwndDlg)
{
  HWND hwndList = GetDlgItem(hwndDlg,IDC_FILEMRU);
  LPFILEMRUIICONJOB pJob;
  LV_ITEM lvi;
  int cItems = ListView_GetItemCount(hwndList);
  int iItem;

  FileMRUIcon_Cancel(hwndDlg);
  if (cItems <= 0)
    return;

  pJob = (LPFILEMRUIICONJOB)HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,
      sizeof(FILEMRUIICONJOB));
  if (pJob == NULL)
    return;

  pJob->pszPaths = (LPWSTR)HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,
      (SIZE_T)cItems * MAX_PATH_LONG * sizeof(WCHAR));
  if (pJob->pszPaths == NULL) {
    HeapFree(GetProcessHeap(),0,pJob);
    return;
  }

  pJob->cRefs = 1;
  pJob->hwndDlg = hwndDlg;
  pJob->uId = (UINT)InterlockedIncrement(&g_uFileMRUIconJobId);
  pJob->bNoFadeHidden = flagNoFadeHidden;
  pJob->cItems = cItems;

  ZeroMemory(&lvi,sizeof(LV_ITEM));
  lvi.mask = LVIF_TEXT;
  for (iItem = 0; iItem < cItems; iItem++) {
    lvi.pszText = pJob->pszPaths + (size_t)iItem * MAX_PATH_LONG;
    lvi.cchTextMax = MAX_PATH_LONG;
    lvi.iItem = iItem;
    ListView_GetItem(hwndList,&lvi);
  }

  InterlockedIncrement(&pJob->cRefs);
  if (!WorkerPool_Submit(WorkerPool_GetShared(),FileMRUIconThread,pJob)) {
    FileMRUIconJob_Release(pJob);   // worker reference
    FileMRUIconJob_Release(pJob);   // dialog reference
    return;
  }

  if (!SetProp(hwndDlg,pFileMRUIconJobProp,(HANDLE)pJob)) {
    // No property to cancel through: drop the dialog reference and let the
    // worker free the job when it finishes.
    FileMRUIconJob_Release(pJob);
  }
}

// Applies one icon to the list view when it still belongs to the current job.
static void FileMRUIcon_Apply(HWND hwndDlg, LPFILEMRUIICONRESULT pResult)
{
  LPFILEMRUIICONJOB pJob = (LPFILEMRUIICONJOB)GetProp(hwndDlg,pFileMRUIconJobProp);
  LV_ITEM lvi;

  if (pJob == NULL || pResult->uId != pJob->uId)
    return;

  ZeroMemory(&lvi,sizeof(LV_ITEM));
  lvi.mask = LVIF_IMAGE;
  lvi.iItem = pResult->iItem;
  lvi.iImage = pResult->iImage;

  if (pResult->stateMask != 0) {
    lvi.mask |= LVIF_STATE;
    lvi.stateMask = pResult->stateMask;
    lvi.state = pResult->state;
  }

  ListView_SetItem(GetDlgItem(hwndDlg,IDC_FILEMRU),&lvi);
}

INT_PTR CALLBACK FileMRUDlgProc(HWND hwnd,UINT umsg,WPARAM wParam,LPARAM lParam)
{

  switch(umsg)
  {

    case WM_INITDIALOG:
      {
        SHFILEINFO shfi;
        LVCOLUMN lvc = { LVCF_FMT|LVCF_TEXT, LVCFMT_LEFT, 0, L"", -1, 0, 0, 0 };

        SetWindowLongPtr(hwnd,DWLP_USER,(LONG_PTR)lParam);

        ResizeDlg_Init(hwnd,cxFileMRUDlg,cyFileMRUDlg,IDC_RESIZEGRIP);

        ListView_SetImageList(GetDlgItem(hwnd,IDC_FILEMRU),
          (HIMAGELIST)SHGetFileInfo(L"C:\\",0,&shfi,sizeof(SHFILEINFO),SHGFI_SMALLICON | SHGFI_SYSICONINDEX),
          LVSIL_SMALL);

        ListView_SetImageList(GetDlgItem(hwnd,IDC_FILEMRU),
          (HIMAGELIST)SHGetFileInfo(L"C:\\",0,&shfi,sizeof(SHFILEINFO),SHGFI_LARGEICON | SHGFI_SYSICONINDEX),
          LVSIL_NORMAL);

        //SetExplorerTheme(GetDlgItem(hwnd,IDC_FILEMRU));
        ListView_SetExtendedListViewStyle(GetDlgItem(hwnd,IDC_FILEMRU),/*LVS_EX_FULLROWSELECT|*/LVS_EX_DOUBLEBUFFER|LVS_EX_LABELTIP);
        ListView_InsertColumn(GetDlgItem(hwnd,IDC_FILEMRU),0,&lvc);

        // Update view
        SendMessage(hwnd,WM_COMMAND,MAKELONG(0x00A0,1),0);

        if (bSaveRecentFiles)
          CheckDlgButton(hwnd,IDC_SAVEMRU,BST_CHECKED);

        CenterDlgInParent(hwnd);
      }
      return TRUE;


    case WM_DESTROY:
      {
        FileMRUIcon_Cancel(hwnd);

        bSaveRecentFiles = (IsDlgButtonChecked(hwnd,IDC_SAVEMRU)) ? 1 : 0;

        ResizeDlg_Destroy(hwnd,&cxFileMRUDlg,&cyFileMRUDlg);
      }
      return FALSE;


    case WM_FILEMRUICON:
      {
        LPFILEMRUIICONRESULT pResult = (LPFILEMRUIICONRESULT)lParam;
        if (pResult != NULL) {
          FileMRUIcon_Apply(hwnd,pResult);
          HeapFree(GetProcessHeap(),0,pResult);
        }
      }
      return TRUE;



    case WM_SIZE:
      {
        int dx;
        int dy;
        HDWP hdwp;

        ResizeDlg_Size(hwnd,lParam,&dx,&dy);

        hdwp = BeginDeferWindowPos(5);
        hdwp = DeferCtlPos(hdwp,hwnd,IDC_RESIZEGRIP,dx,dy,SWP_NOSIZE);
        hdwp = DeferCtlPos(hdwp,hwnd,IDOK,dx,dy,SWP_NOSIZE);
        hdwp = DeferCtlPos(hdwp,hwnd,IDCANCEL,dx,dy,SWP_NOSIZE);
        hdwp = DeferCtlPos(hdwp,hwnd,IDC_FILEMRU,dx,dy,SWP_NOMOVE);
        hdwp = DeferCtlPos(hdwp,hwnd,IDC_SAVEMRU,0,dy,SWP_NOSIZE);
        EndDeferWindowPos(hdwp);
        ListView_SetColumnWidth(GetDlgItem(hwnd,IDC_FILEMRU),0,LVSCW_AUTOSIZE_USEHEADER);
      }
      return TRUE;


    case WM_GETMINMAXINFO:
      ResizeDlg_GetMinMaxInfo(hwnd,lParam);
      return TRUE;


    case WM_NOTIFY: {
      if (((LPNMHDR)(lParam))->idFrom == IDC_FILEMRU) {

      switch (((LPNMHDR)(lParam))->code) {

        case NM_DBLCLK:
          SendMessage(hwnd,WM_COMMAND,MAKELONG(IDOK,1),0);
          break;


        case LVN_GETDISPINFO: {
            /*
            LV_DISPINFO *lpdi = (LPVOID)lParam;

            if (lpdi->item.mask & LVIF_IMAGE) {

              WCHAR tch[MAX_PATH_LONG];
              LV_ITEM lvi;
              SHFILEINFO shfi;
              DWORD dwFlags = SHGFI_SMALLICON | SHGFI_SYSICONINDEX | SHGFI_ATTRIBUTES | SHGFI_ATTR_SPECIFIED;
              DWORD dwAttr  = 0;

              ZeroMemory(&lvi,sizeof(LV_ITEM));

              lvi.mask = LVIF_TEXT;
              lvi.pszText = tch;
              lvi.cchTextMax = COUNTOF(tch);
              lvi.iItem = lpdi->item.iItem;

              ListView_GetItem(GetDlgItem(hwnd,IDC_FILEMRU),&lvi);

              if (!PathFileExistsLong(tch)) {
                dwFlags |= SHGFI_USEFILEATTRIBUTES;
                dwAttr = FILE_ATTRIBUTE_NORMAL;
                shfi.dwAttributes = 0;
                SHGetFileInfo(PathFindFileName(tch),dwAttr,&shfi,sizeof(SHFILEINFO),dwFlags);
              }

              else {
                shfi.dwAttributes = SFGAO_LINK | SFGAO_SHARE;
                SHGetFileInfo(tch,dwAttr,&shfi,sizeof(SHFILEINFO),dwFlags);
              }

              lpdi->item.iImage = shfi.iIcon;
              lpdi->item.mask |= LVIF_DI_SETITEM;

              lpdi->item.stateMask = 0;
              lpdi->item.state = 0;

              if (shfi.dwAttributes & SFGAO_LINK) {
                lpdi->item.mask |= LVIF_STATE;
                lpdi->item.stateMask |= LVIS_OVERLAYMASK;
                lpdi->item.state |= INDEXTOOVERLAYMASK(2);
              }

              if (shfi.dwAttributes & SFGAO_SHARE) {
                lpdi->item.mask |= LVIF_STATE;
                lpdi->item.stateMask |= LVIS_OVERLAYMASK;
                lpdi->item.state |= INDEXTOOVERLAYMASK(1);
              }

              dwAttr = PathGetFileAttributes(tch);

              if (!flagNoFadeHidden &&
                  dwAttr != INVALID_FILE_ATTRIBUTES &&
                  dwAttr & (FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM)) {
                lpdi->item.mask |= LVIF_STATE;
                lpdi->item.stateMask |= LVIS_CUT;
                lpdi->item.state |= LVIS_CUT;
              }
            }
            */
          }
          break;


        case LVN_ITEMCHANGED:
        case LVN_DELETEITEM:
            EnableWindow(GetDlgItem(hwnd,IDOK),ListView_GetSelectedCount(GetDlgItem(hwnd,IDC_FILEMRU)));
            break;
          }
        }
      }

      return TRUE;


    case WM_COMMAND:

      switch(LOWORD(wParam))
      {

        case 0x00A0:
          {
            int i;
            WCHAR tch[MAX_PATH_LONG];
            LV_ITEM lvi;
            SHFILEINFO shfi;

            FileMRUIcon_Cancel(hwnd);

            ListView_DeleteAllItems(GetDlgItem(hwnd,IDC_FILEMRU));

            ZeroMemory(&lvi,sizeof(LV_ITEM));
            lvi.mask = LVIF_TEXT | LVIF_IMAGE;

            SHGetFileInfo(L"Icon",FILE_ATTRIBUTE_NORMAL,&shfi,sizeof(SHFILEINFO),
              SHGFI_USEFILEATTRIBUTES | SHGFI_SMALLICON | SHGFI_SYSICONINDEX);
            lvi.iImage = shfi.iIcon;

            for (i = 0; i < MRU_Enum(pFileMRU,0,NULL,0); i++) {
              MRU_Enum(pFileMRU,i,tch,COUNTOF(tch));
              PathAbsoluteFromApp(tch,NULL,0,TRUE);
              //  SendDlgItemMessage(hwnd,IDC_FILEMRU,LB_ADDSTRING,0,(LPARAM)tch); }
              //  SendDlgItemMessage(hwnd,IDC_FILEMRU,LB_SETCARETINDEX,0,FALSE);
              lvi.iItem = i;
              lvi.pszText = tch;
              ListView_InsertItem(GetDlgItem(hwnd,IDC_FILEMRU),&lvi);
            }

            ListView_SetItemState(GetDlgItem(hwnd,IDC_FILEMRU),0,LVIS_FOCUSED,LVIS_FOCUSED);
            ListView_SetColumnWidth(GetDlgItem(hwnd,IDC_FILEMRU),0,LVSCW_AUTOSIZE_USEHEADER);

            FileMRUIcon_Start(hwnd);
          }
          break;

        case IDC_FILEMRU:
          break;


        case IDOK:
          {
            WCHAR tch[MAX_PATH_LONG];
            //int  iItem;

            //if ((iItem = SendDlgItemMessage(hwnd,IDC_FILEMRU,LB_GETCURSEL,0,0)) != LB_ERR)
            if (ListView_GetSelectedCount(GetDlgItem(hwnd,IDC_FILEMRU)))
            {
              //SendDlgItemMessage(hwnd,IDC_FILEMRU,LB_GETTEXT,(WPARAM)iItem,(LPARAM)tch);
              LV_ITEM lvi;
              ZeroMemory(&lvi,sizeof(LV_ITEM));

              lvi.mask = LVIF_TEXT;
              lvi.pszText = tch;
              lvi.cchTextMax = COUNTOF(tch);
              lvi.iItem = ListView_GetNextItem(GetDlgItem(hwnd,IDC_FILEMRU),-1,LVNI_ALL | LVNI_SELECTED);

              ListView_GetItem(GetDlgItem(hwnd,IDC_FILEMRU),&lvi);

              PathUnquoteSpacesLong(tch);

              if (!PathFileExistsLong(tch)) {

                // Ask...
                if (IDYES == MsgBox(MBYESNO,IDS_ERR_MRUDLG)) {

                    MRU_Delete(pFileMRU,lvi.iItem);
                    MRU_DeleteFileFromStore(pFileMRU,tch);

                    //SendDlgItemMessage(hwnd,IDC_FILEMRU,LB_DELETESTRING,(WPARAM)iItem,0);
                    //ListView_DeleteItem(GetDlgItem(hwnd,IDC_FILEMRU),lvi.iItem);
                    // must use IDM_VIEW_REFRESH, index might change...
                    SendMessage(hwnd,WM_COMMAND,MAKELONG(0x00A0,1),0);

                    //EnableWindow(GetDlgItem(hwnd,IDOK),
                    //  (LB_ERR != SendDlgItemMessage(hwnd,IDC_GOTO,LB_GETCURSEL,0,0)));

                    EnableWindow(GetDlgItem(hwnd,IDOK),
                      ListView_GetSelectedCount(GetDlgItem(hwnd,IDC_FILEMRU)));
                }
              }

              else {
                lstrcpy((LPWSTR)GetWindowLongPtr(hwnd,DWLP_USER),tch);
                EndDialog(hwnd,IDOK);
              }
            }
          }
          break;


        case IDCANCEL:
          EndDialog(hwnd,IDCANCEL);
          break;

      }

      return TRUE;

  }

  return FALSE;

}


//=============================================================================
//
//  FileMRUDlg()
//
//
BOOL FileMRUDlg(HWND hwnd,LPWSTR lpstrFile)
{

  if (IDOK == ThemedDialogBoxParam(g_hInstance,MAKEINTRESOURCE(IDD_FILEMRU),
                hwnd,FileMRUDlgProc,(LPARAM)lpstrFile))
    return TRUE;
  else
    return FALSE;

}


//=============================================================================
//
//  ChangeNotifyDlgProc()
//
//  Controls: 100 Radio Button
//            101 Radio Button
//            102 Radio Button
//            103 Check Box
//
extern int iFileWatchingMode;
extern BOOL bResetFileWatching;

INT_PTR CALLBACK ChangeNotifyDlgProc(HWND hwnd,UINT umsg,WPARAM wParam,LPARAM lParam)
{
  switch(umsg)
  {
    case WM_INITDIALOG:
      CheckRadioButton(hwnd,100,102,100+iFileWatchingMode);
      if (bResetFileWatching)
        CheckDlgButton(hwnd,103,BST_CHECKED);
      CenterDlgInParent(hwnd);
      return TRUE;

    case WM_COMMAND:
      switch(LOWORD(wParam))
      {
        case IDOK:
          if (IsDlgButtonChecked(hwnd,100) == BST_CHECKED)
            iFileWatchingMode = 0;
          else if (IsDlgButtonChecked(hwnd,101) == BST_CHECKED)
            iFileWatchingMode = 1;
          else
            iFileWatchingMode = 2;
          bResetFileWatching = (IsDlgButtonChecked(hwnd,103) == BST_CHECKED) ? TRUE : FALSE;
          EndDialog(hwnd,IDOK);
          break;

        case IDCANCEL:
          EndDialog(hwnd,IDCANCEL);
          break;
      }
      return TRUE;
  }
  return FALSE;
}


//=============================================================================
//
//  ChangeNotifyDlg()
//
BOOL ChangeNotifyDlg(HWND hwnd)
{

  INT_PTR iResult;

  iResult = ThemedDialogBoxParam(
              g_hInstance,
              MAKEINTRESOURCEW(IDD_CHANGENOTIFY),
              hwnd,
              ChangeNotifyDlgProc,
              0);

  return (iResult == IDOK) ? TRUE : FALSE;

}


//=============================================================================
//
//  ColumnWrapDlgProc()
//
//  Controls: 100 Edit
//
INT_PTR CALLBACK ColumnWrapDlgProc(HWND hwnd,UINT umsg,WPARAM wParam,LPARAM lParam)
{

  static int *piNumber;

  switch(umsg)
  {

    case WM_INITDIALOG:
      {

        piNumber = (int*)lParam;

        SetDlgItemInt(hwnd,100,*piNumber,FALSE);
        SendDlgItemMessage(hwnd,100,EM_LIMITTEXT,15,0);

        CenterDlgInParent(hwnd);

      }
      return TRUE;


    case WM_COMMAND:

      switch(LOWORD(wParam))
      {

        case IDOK: {

          BOOL fTranslated;

          int iNewNumber = GetDlgItemInt(hwnd,100,&fTranslated,FALSE);

          if (fTranslated)
          {
            *piNumber = iNewNumber;

            EndDialog(hwnd,IDOK);
          }

          else
            PostMessage(hwnd,WM_NEXTDLGCTL,(WPARAM)(GetDlgItem(hwnd,100)),1);

          }
          break;


        case IDCANCEL:
          EndDialog(hwnd,IDCANCEL);
          break;

      }

      return TRUE;

  }

  return FALSE;

}


//=============================================================================
//
//  ColumnWrapDlg()
//
BOOL ColumnWrapDlg(HWND hwnd,UINT uidDlg,int *iNumber)
{

  INT_PTR iResult;

  iResult = ThemedDialogBoxParam(
              g_hInstance,
              MAKEINTRESOURCE(uidDlg),
              hwnd,
              ColumnWrapDlgProc,(LPARAM)iNumber);

  return (iResult == IDOK) ? TRUE : FALSE;

}


//=============================================================================
//
//  WordWrapSettingsDlgProc()
//
//  Controls: 100 Combo
//            101 Combo
//            102 Combo
//            103 Combo
//            200 Text
//            201 Text
//            202 Text
//            203 Text
//
extern int  iWordWrapMode;
extern int  iWordWrapIndent;
extern int  iWordWrapSymbols;
extern BOOL bShowWordWrapSymbols;

INT_PTR CALLBACK WordWrapSettingsDlgProc(HWND hwnd,UINT umsg,WPARAM wParam,LPARAM lParam)
{

  switch(umsg)
  {

    case WM_INITDIALOG:
      {

        WCHAR tch[512];
        WCHAR *p1, *p2;
        int i;

        for (i = 0; i < 4; i++) {
          GetDlgItemText(hwnd,200+i,tch,COUNTOF(tch));
          lstrcat(tch,L"|");
          p1 = tch;
          while (p2 = StrChr(p1,L'|')) {
            *p2++ = L'\0';
            if (*p1)
              SendDlgItemMessage(hwnd,100+i,CB_ADDSTRING,0,(LPARAM)p1);
            p1 = p2;
          }

          SendDlgItemMessage(hwnd,100+i,CB_SETEXTENDEDUI,TRUE,0);
        }

        SendDlgItemMessage(hwnd,100,CB_SETCURSEL,(WPARAM)iWordWrapIndent,0);
        SendDlgItemMessage(hwnd,101,CB_SETCURSEL,(WPARAM)(bShowWordWrapSymbols) ? iWordWrapSymbols%10 : 0,0);
        SendDlgItemMessage(hwnd,102,CB_SETCURSEL,(WPARAM)(bShowWordWrapSymbols) ? ((iWordWrapSymbols%100)-(iWordWrapSymbols%10))/10 : 0,0);
        SendDlgItemMessage(hwnd,103,CB_SETCURSEL,(WPARAM)iWordWrapMode,0);

        CenterDlgInParent(hwnd);

      }
      return TRUE;


    case WM_COMMAND:

      switch(LOWORD(wParam))
      {

        case IDOK: {

            int iSel, iSel2;

            iSel = (int)SendDlgItemMessage(hwnd,100,CB_GETCURSEL,0,0);
            iWordWrapIndent = iSel;

            bShowWordWrapSymbols = FALSE;
            iSel = (int)SendDlgItemMessage(hwnd,101,CB_GETCURSEL,0,0);
            iSel2 = (int)SendDlgItemMessage(hwnd,102,CB_GETCURSEL,0,0);
            if (iSel > 0 || iSel2 > 0) {
              bShowWordWrapSymbols = TRUE;
              iWordWrapSymbols = iSel + iSel2*10;
            }

            iSel = (int)SendDlgItemMessage(hwnd,103,CB_GETCURSEL,0,0);
            iWordWrapMode = iSel;

            EndDialog(hwnd,IDOK);
          }
          break;


        case IDCANCEL:
          EndDialog(hwnd,IDCANCEL);
          break;

      }

      return TRUE;

  }

  return FALSE;

}


//=============================================================================
//
//  WordWrapSettingsDlg()
//
BOOL WordWrapSettingsDlg(HWND hwnd,UINT uidDlg,int *iNumber)
{

  INT_PTR iResult;

  iResult = ThemedDialogBoxParam(
              g_hInstance,
              MAKEINTRESOURCE(uidDlg),
              hwnd,
              WordWrapSettingsDlgProc,(LPARAM)iNumber);

  return (iResult == IDOK) ? TRUE : FALSE;

}


//=============================================================================
//
//  LongLineSettingsDlgProc()
//
//  Controls: 100 Edit
//            101 Radio1
//            102 Radio2
//
extern int iLongLineMode;

INT_PTR CALLBACK LongLineSettingsDlgProc(HWND hwnd,UINT umsg,WPARAM wParam,LPARAM lParam)
{

  static int *piNumber;

  switch(umsg)
  {

    case WM_INITDIALOG:
      {

        piNumber = (int*)lParam;

        SetDlgItemInt(hwnd,100,*piNumber,FALSE);
        SendDlgItemMessage(hwnd,100,EM_LIMITTEXT,15,0);

        if (iLongLineMode == EDGE_LINE)
          CheckRadioButton(hwnd,101,102,101);
        else
          CheckRadioButton(hwnd,101,102,102);

        CenterDlgInParent(hwnd);

      }
      return TRUE;


    case WM_COMMAND:

      switch(LOWORD(wParam))
      {

        case IDOK: {

          BOOL fTranslated;

          int iNewNumber = GetDlgItemInt(hwnd,100,&fTranslated,FALSE);

          if (fTranslated)
          {
            *piNumber = iNewNumber;

            iLongLineMode = (IsDlgButtonChecked(hwnd,101)) ? EDGE_LINE : EDGE_BACKGROUND;

            EndDialog(hwnd,IDOK);
          }

          else
            PostMessage(hwnd,WM_NEXTDLGCTL,(WPARAM)(GetDlgItem(hwnd,100)),1);

          }
          break;


        case IDCANCEL:
          EndDialog(hwnd,IDCANCEL);
          break;

      }

      return TRUE;

  }

  return FALSE;

}


//=============================================================================
//
//  LongLineSettingsDlg()
//
BOOL LongLineSettingsDlg(HWND hwnd,UINT uidDlg,int *iNumber)
{

  INT_PTR iResult;

  iResult = ThemedDialogBoxParam(
              g_hInstance,
              MAKEINTRESOURCE(uidDlg),
              hwnd,
              LongLineSettingsDlgProc,(LPARAM)iNumber);

  return (iResult == IDOK) ? TRUE : FALSE;

}


//=============================================================================
//
//  TabSettingsDlgProc()
//
//  Controls: 100 Edit
//            101 Edit
//            102 Check
//            103 Check
//            104 Check
//
extern int iTabWidth;
extern int iIndentWidth;
extern BOOL bTabsAsSpaces;
extern BOOL bTabIndents;
extern BOOL bBackspaceUnindents;

INT_PTR CALLBACK TabSettingsDlgProc(HWND hwnd,UINT umsg,WPARAM wParam,LPARAM lParam)
{

  switch(umsg)
  {

    case WM_INITDIALOG:
      {

        SetDlgItemInt(hwnd,100,iTabWidth,FALSE);
        SendDlgItemMessage(hwnd,100,EM_LIMITTEXT,15,0);

        SetDlgItemInt(hwnd,101,iIndentWidth,FALSE);
        SendDlgItemMessage(hwnd,101,EM_LIMITTEXT,15,0);

        if (bTabsAsSpaces)
          CheckDlgButton(hwnd,102,BST_CHECKED);

        if (bTabIndents)
          CheckDlgButton(hwnd,103,BST_CHECKED);

        if (bBackspaceUnindents)
          CheckDlgButton(hwnd,104,BST_CHECKED);

        CenterDlgInParent(hwnd);

      }
      return TRUE;


    case WM_COMMAND:

      switch(LOWORD(wParam))
      {

        case IDOK: {

          BOOL fTranslated1,fTranslated2;

          int iNewTabWidth = GetDlgItemInt(hwnd,100,&fTranslated1,FALSE);
          int iNewIndentWidth = GetDlgItemInt(hwnd,101,&fTranslated2,FALSE);

          if (fTranslated1 && fTranslated2)
          {
            iTabWidth = iNewTabWidth;
            iIndentWidth = iNewIndentWidth;

            bTabsAsSpaces = (IsDlgButtonChecked(hwnd,102)) ? TRUE : FALSE;

            bTabIndents = (IsDlgButtonChecked(hwnd,103)) ? TRUE : FALSE;

            bBackspaceUnindents = (IsDlgButtonChecked(hwnd,104)) ? TRUE : FALSE;

            EndDialog(hwnd,IDOK);
          }

          else
            PostMessage(hwnd,WM_NEXTDLGCTL,(WPARAM)(GetDlgItem(hwnd,(fTranslated1) ? 101 : 100)),1);

          }
          break;


        case IDCANCEL:
          EndDialog(hwnd,IDCANCEL);
          break;

      }

      return TRUE;

  }

  return FALSE;

}


//=============================================================================
//
//  TabSettingsDlg()
//
BOOL TabSettingsDlg(HWND hwnd,UINT uidDlg,int *iNumber)
{

  INT_PTR iResult;

  iResult = ThemedDialogBoxParam(
              g_hInstance,
              MAKEINTRESOURCE(uidDlg),
              hwnd,
              TabSettingsDlgProc,(LPARAM)iNumber);

  return (iResult == IDOK) ? TRUE : FALSE;

}


//=============================================================================
//
//  DateTimeFormatDlgProc()
//
//  Controls: 100 Short format edit
//            101 Short format preview
//            102 Long format edit
//            103 Long format preview
//
typedef struct _DATETIMEFORMATDLG
{
  LPWSTR pszShort;
  int    cchShort;
  LPWSTR pszLong;
  int    cchLong;
  WCHAR  szDefaultShort[256];
  WCHAR  szDefaultLong[256];
} DATETIMEFORMATDLG, *PDATETIMEFORMATDLG;

static void DateTimeFormatUpdatePreview(HWND hwnd,int iEdit,int iPreview,
                                        BOOL bLongFormat)
{
  WCHAR szFormat[256];
  WCHAR szValue[512];
  WCHAR szPreview[600];
  SYSTEMTIME st;

  GetDlgItemText(hwnd,iEdit,szFormat,COUNTOF(szFormat));
  GetLocalTime(&st);
  if (FormatDateTime(&st,szFormat,bLongFormat,szValue,COUNTOF(szValue)))
    wsprintf(szPreview,L"Preview: %s",szValue);
  else
    lstrcpy(szPreview,L"Preview: (invalid format)");
  SetDlgItemText(hwnd,iPreview,szPreview);
}

INT_PTR CALLBACK DateTimeFormatDlgProc(HWND hwnd,UINT umsg,WPARAM wParam,LPARAM lParam)
{
  PDATETIMEFORMATDLG pDlg;

  switch(umsg)
  {
    case WM_INITDIALOG:
      {
        pDlg = (PDATETIMEFORMATDLG)lParam;
        SetWindowLongPtr(hwnd,DWLP_USER,(LONG_PTR)pDlg);

        GetDateTimeDefaultFormat(FALSE,pDlg->szDefaultShort,
          COUNTOF(pDlg->szDefaultShort));
        GetDateTimeDefaultFormat(TRUE,pDlg->szDefaultLong,
          COUNTOF(pDlg->szDefaultLong));

        SetDlgItemText(hwnd,100,
          pDlg->pszShort[0] ? pDlg->pszShort : pDlg->szDefaultShort);
        SetDlgItemText(hwnd,102,
          pDlg->pszLong[0] ? pDlg->pszLong : pDlg->szDefaultLong);
        SendDlgItemMessage(hwnd,100,EM_LIMITTEXT,255,0);
        SendDlgItemMessage(hwnd,102,EM_LIMITTEXT,255,0);

        DateTimeFormatUpdatePreview(hwnd,100,101,FALSE);
        DateTimeFormatUpdatePreview(hwnd,102,103,TRUE);
        CenterDlgInParent(hwnd);
      }
      return TRUE;

    case WM_COMMAND:
      pDlg = (PDATETIMEFORMATDLG)GetWindowLongPtr(hwnd,DWLP_USER);
      if (pDlg == NULL)
        break;

      switch(LOWORD(wParam))
      {
        case 100:
          if (HIWORD(wParam) == EN_CHANGE)
            DateTimeFormatUpdatePreview(hwnd,100,101,FALSE);
          break;

        case 102:
          if (HIWORD(wParam) == EN_CHANGE)
            DateTimeFormatUpdatePreview(hwnd,102,103,TRUE);
          break;

        case IDOK:
          {
            WCHAR szText[256];

            GetDlgItemText(hwnd,100,szText,COUNTOF(szText));
            if (lstrcmp(szText,pDlg->szDefaultShort) == 0)
              szText[0] = L'\0';
            lstrcpyn(pDlg->pszShort,szText,pDlg->cchShort);

            GetDlgItemText(hwnd,102,szText,COUNTOF(szText));
            if (lstrcmp(szText,pDlg->szDefaultLong) == 0)
              szText[0] = L'\0';
            lstrcpyn(pDlg->pszLong,szText,pDlg->cchLong);

            EndDialog(hwnd,IDOK);
          }
          break;

        case IDCANCEL:
          EndDialog(hwnd,IDCANCEL);
          break;
      }
      return TRUE;
  }

  return FALSE;
}

BOOL DateTimeFormatDlg(HWND hwnd,UINT uidDlg,LPWSTR pszShort,int cchShort,
                       LPWSTR pszLong,int cchLong)
{
  DATETIMEFORMATDLG dlg;
  INT_PTR iResult;

  dlg.pszShort = pszShort;
  dlg.cchShort = cchShort;
  dlg.pszLong = pszLong;
  dlg.cchLong = cchLong;

  iResult = ThemedDialogBoxParam(
              g_hInstance,
              MAKEINTRESOURCE(uidDlg),
              hwnd,
              DateTimeFormatDlgProc,(LPARAM)&dlg);

  return (iResult == IDOK) ? TRUE : FALSE;
}


//=============================================================================
//
//  DpiScaleDlgProc()
//
//  Controls: 100 scale percent edit
//            101 scale percent spin control
//
typedef struct _DPISCALEDLG
{
  int *piScale;
} DPISCALEDLG, *PDPISCALEDLG;

INT_PTR CALLBACK DpiScaleDlgProc(HWND hwnd,UINT umsg,WPARAM wParam,LPARAM lParam)
{
  PDPISCALEDLG pDlg;

  switch(umsg)
  {
    case WM_INITDIALOG:
      {
        pDlg = (PDPISCALEDLG)lParam;
        SetWindowLongPtr(hwnd,DWLP_USER,(LONG_PTR)pDlg);

        SendDlgItemMessage(hwnd,101,UDM_SETRANGE,0,
          MAKELPARAM(DPI_SCALE_MAX,DPI_SCALE_MIN));
        SetDlgItemInt(hwnd,100,(UINT)*pDlg->piScale,FALSE);
        SendDlgItemMessage(hwnd,101,UDM_SETPOS32,0,(LPARAM)*pDlg->piScale);
        CenterDlgInParent(hwnd);
      }
      return TRUE;

    case WM_COMMAND:
      pDlg = (PDPISCALEDLG)GetWindowLongPtr(hwnd,DWLP_USER);
      if (pDlg == NULL)
        break;

      switch(LOWORD(wParam))
      {
        case IDOK:
          {
            BOOL fTranslated = FALSE;
            int iNewScale = (int)GetDlgItemInt(hwnd,100,&fTranslated,FALSE);

            if (fTranslated && iNewScale >= DPI_SCALE_MIN && iNewScale <= DPI_SCALE_MAX) {
              *pDlg->piScale = iNewScale;
              EndDialog(hwnd,IDOK);
            }
            else {
              MessageBeep(MB_ICONWARNING);
              SendDlgItemMessage(hwnd,100,EM_SETSEL,0,-1);
              SetFocus(GetDlgItem(hwnd,100));
            }
          }
          break;

        case IDCANCEL:
          EndDialog(hwnd,IDCANCEL);
          break;
      }
      return TRUE;
  }

  return FALSE;
}

BOOL DpiScaleDlg(HWND hwnd,UINT uidDlg,int *piScale)
{
  DPISCALEDLG dlg;
  INT_PTR iResult;

  dlg.piScale = piScale;

  iResult = ThemedDialogBoxParam(
              g_hInstance,
              MAKEINTRESOURCE(uidDlg),
              hwnd,
              DpiScaleDlgProc,(LPARAM)&dlg);

  return (iResult == IDOK) ? TRUE : FALSE;
}


//=============================================================================
//
//  ScaleEncodingBitmap() - Scale the encoding icon strip with the program DPI.
//
static HBITMAP ScaleEncodingBitmap(HBITMAP hbmp,int iPercent)
{
  BITMAP bm;
  HBITMAP hbmpScaled;

  if (!hbmp || iPercent == DPI_SCALE_DEFAULT)
    return hbmp;

  if (GetObject(hbmp,sizeof(bm),&bm)) {
    hbmpScaled = (HBITMAP)CopyImage(hbmp,IMAGE_BITMAP,
      MulDiv(bm.bmWidth,iPercent,DPI_SCALE_DEFAULT),
      MulDiv(bm.bmHeight,iPercent,DPI_SCALE_DEFAULT),0);
    if (hbmpScaled) {
      DeleteObject(hbmp);
      return hbmpScaled;
    }
  }
  return hbmp;
}


//=============================================================================
//
//  SelectDefEncodingDlgProc()
//
//
typedef struct encodedlg {
  BOOL bRecodeOnly;
  int  idEncoding;
  int  cxDlg;
  int  cyDlg;
} ENCODEDLG, *PENCODEDLG;

INT_PTR CALLBACK SelectDefEncodingDlgProc(HWND hwnd,UINT umsg,WPARAM wParam,LPARAM lParam)
{
  static PENCODEDLG pdd;

  switch(umsg)
  {
    case WM_INITDIALOG:
      {
        HBITMAP hbmp;
        HIMAGELIST himl;

        pdd = (PENCODEDLG)lParam;

        hbmp = LoadImage(g_hInstance,MAKEINTRESOURCE(IDB_ENCODING),IMAGE_BITMAP,0,0,LR_CREATEDIBSECTION);
        hbmp = ScaleEncodingBitmap(hbmp,GetDpiScale());
        himl = ImageList_Create(ScaleDpi(16),ScaleDpi(16),ILC_COLOR32|ILC_MASK,0,0);
        ImageList_AddMasked(himl,hbmp,CLR_DEFAULT);
        DeleteObject(hbmp);
        SendDlgItemMessage(hwnd,IDC_ENCODINGLIST,CBEM_SETIMAGELIST,0,(LPARAM)himl);
        SendDlgItemMessage(hwnd,IDC_ENCODINGLIST,CB_SETEXTENDEDUI,TRUE,0);

        Encoding_AddToComboboxEx(GetDlgItem(hwnd,IDC_ENCODINGLIST),pdd->idEncoding,0);

        if (bSkipUnicodeDetection)
          CheckDlgButton(hwnd,IDC_NOUNICODEDETECTION,BST_CHECKED);

        if (bLoadASCIIasUTF8)
          CheckDlgButton(hwnd,IDC_ASCIIASUTF8,BST_CHECKED);

        if (bLoadNFOasOEM)
          CheckDlgButton(hwnd,IDC_NFOASOEM,BST_CHECKED);

        if (bNoEncodingTags)
          CheckDlgButton(hwnd,IDC_ENCODINGFROMFILEVARS,BST_CHECKED);

        CenterDlgInParent(hwnd);
      }
      return TRUE;


    case WM_COMMAND:
      switch(LOWORD(wParam))
      {
        case IDOK: {
            if (Encoding_GetFromComboboxEx(GetDlgItem(hwnd,IDC_ENCODINGLIST),&pdd->idEncoding)) {
              bSkipUnicodeDetection = (IsDlgButtonChecked(hwnd,IDC_NOUNICODEDETECTION) == BST_CHECKED) ? 1 : 0;
              bLoadASCIIasUTF8 = (IsDlgButtonChecked(hwnd,IDC_ASCIIASUTF8) == BST_CHECKED) ? 1 : 0;
              bLoadNFOasOEM = (IsDlgButtonChecked(hwnd,IDC_NFOASOEM) == BST_CHECKED) ? 1 : 0;
              bNoEncodingTags = (IsDlgButtonChecked(hwnd,IDC_ENCODINGFROMFILEVARS) == BST_CHECKED) ? 1 : 0;
              EndDialog(hwnd,IDOK);
            }
            else
              PostMessage(hwnd,WM_NEXTDLGCTL,(WPARAM)(GetDlgItem(hwnd,IDC_ENCODINGLIST)),1);
          }
          break;

        case IDCANCEL:
          EndDialog(hwnd,IDCANCEL);
          break;
      }
      return TRUE;
  }
  return FALSE;
}


//=============================================================================
//
//  SelectDefEncodingDlg()
//
BOOL SelectDefEncodingDlg(HWND hwnd,int *pidREncoding)
{

  INT_PTR iResult;
  ENCODEDLG dd;

  dd.bRecodeOnly = FALSE;
  dd.idEncoding = *pidREncoding;

  iResult = ThemedDialogBoxParam(
              g_hInstance,
              MAKEINTRESOURCE(IDD_DEFENCODING),
              hwnd,
              SelectDefEncodingDlgProc,
              (LPARAM)&dd);

  if (iResult == IDOK) {
    *pidREncoding = dd.idEncoding;
    return(TRUE);
  }
  else
    return(FALSE);

}


//=============================================================================
//
//  SelectEncodingDlgProc()
//
//
INT_PTR CALLBACK SelectEncodingDlgProc(HWND hwnd,UINT umsg,WPARAM wParam,LPARAM lParam)
{

  static PENCODEDLG pdd;
  static HWND hwndLV;

  switch(umsg)
  {

    case WM_INITDIALOG:
      {
        LVCOLUMN lvc = { LVCF_FMT|LVCF_TEXT, LVCFMT_LEFT, 0, L"", -1, 0, 0, 0 };
        HBITMAP hbmp;
        HIMAGELIST himl;

        pdd = (PENCODEDLG)lParam;

        ResizeDlg_Init(hwnd,pdd->cxDlg,pdd->cyDlg,IDC_RESIZEGRIP4);

        hwndLV = GetDlgItem(hwnd,IDC_ENCODINGLIST);

        hbmp = LoadImage(g_hInstance,MAKEINTRESOURCE(IDB_ENCODING),IMAGE_BITMAP,0,0,LR_CREATEDIBSECTION);
        hbmp = ScaleEncodingBitmap(hbmp,GetDpiScale());
        himl = ImageList_Create(ScaleDpi(16),ScaleDpi(16),ILC_COLOR32|ILC_MASK,0,0);
        ImageList_AddMasked(himl,hbmp,CLR_DEFAULT);
        DeleteObject(hbmp);
        ListView_SetImageList(GetDlgItem(hwnd,IDC_ENCODINGLIST),himl,LVSIL_SMALL);

        //SetExplorerTheme(hwndLV);
        ListView_SetExtendedListViewStyle(hwndLV,/*LVS_EX_FULLROWSELECT|*/LVS_EX_DOUBLEBUFFER|LVS_EX_LABELTIP);
        ListView_InsertColumn(hwndLV,0,&lvc);

        Encoding_AddToListView(hwndLV,pdd->idEncoding,pdd->bRecodeOnly);

        ListView_SetColumnWidth(hwndLV,0,LVSCW_AUTOSIZE_USEHEADER);

        CenterDlgInParent(hwnd);
      }
      return TRUE;


    case WM_DESTROY:
      ResizeDlg_Destroy(hwnd,&pdd->cxDlg,&pdd->cyDlg);
      return FALSE;


    case WM_SIZE:
      {
        int dx;
        int dy;
        HDWP hdwp;

        ResizeDlg_Size(hwnd,lParam,&dx,&dy);

        hdwp = BeginDeferWindowPos(4);
        hdwp = DeferCtlPos(hdwp,hwnd,IDC_RESIZEGRIP4,dx,dy,SWP_NOSIZE);
        hdwp = DeferCtlPos(hdwp,hwnd,IDOK,dx,dy,SWP_NOSIZE);
        hdwp = DeferCtlPos(hdwp,hwnd,IDCANCEL,dx,dy,SWP_NOSIZE);
        hdwp = DeferCtlPos(hdwp,hwnd,IDC_ENCODINGLIST,dx,dy,SWP_NOMOVE);
        EndDeferWindowPos(hdwp);
        ListView_SetColumnWidth(GetDlgItem(hwnd,IDC_ENCODINGLIST),0,LVSCW_AUTOSIZE_USEHEADER);
      }
      return TRUE;


    case WM_GETMINMAXINFO:
      ResizeDlg_GetMinMaxInfo(hwnd,lParam);
      return TRUE;


    case WM_NOTIFY: {
        if (((LPNMHDR)(lParam))->idFrom == IDC_ENCODINGLIST) {

        switch (((LPNMHDR)(lParam))->code) {

          case NM_DBLCLK:
            SendMessage(hwnd,WM_COMMAND,MAKELONG(IDOK,1),0);
            break;

          case LVN_ITEMCHANGED:
          case LVN_DELETEITEM: {
              int i = ListView_GetNextItem(hwndLV,-1,LVNI_ALL | LVNI_SELECTED);
              EnableWindow(GetDlgItem(hwnd,IDOK),i != -1);
            }
            break;
          }
        }
      }
      return TRUE;


    case WM_COMMAND:

      switch(LOWORD(wParam))
      {

        case IDOK:
          if (Encoding_GetFromListView(hwndLV,&pdd->idEncoding))
            EndDialog(hwnd,IDOK);
          else
            PostMessage(hwnd,WM_NEXTDLGCTL,(WPARAM)(GetDlgItem(hwnd,IDC_ENCODINGLIST)),1);
          break;


        case IDCANCEL:
          EndDialog(hwnd,IDCANCEL);
          break;

      }

      return TRUE;

  }

  return FALSE;

}


//=============================================================================
//
//  SelectEncodingDlg()
//
extern int cxEncodingDlg;
extern int cyEncodingDlg;

BOOL SelectEncodingDlg(HWND hwnd,int *pidREncoding)
{

  INT_PTR iResult;
  ENCODEDLG dd;

  dd.bRecodeOnly = FALSE;
  dd.idEncoding = *pidREncoding;
  dd.cxDlg = cxEncodingDlg;
  dd.cyDlg = cyEncodingDlg;

  iResult = ThemedDialogBoxParam(
              g_hInstance,
              MAKEINTRESOURCE(IDD_ENCODING),
              hwnd,
              SelectEncodingDlgProc,
              (LPARAM)&dd);

  cxEncodingDlg = dd.cxDlg;
  cyEncodingDlg = dd.cyDlg;

  if (iResult == IDOK) {
    *pidREncoding = dd.idEncoding;
    return(TRUE);
  }
  else
    return(FALSE);

}


//=============================================================================
//
//  RecodeDlg()
//
extern int cxRecodeDlg;
extern int cyRecodeDlg;

BOOL RecodeDlg(HWND hwnd,int *pidREncoding)
{

  INT_PTR iResult;
  ENCODEDLG dd;

  dd.bRecodeOnly = TRUE;
  dd.idEncoding = *pidREncoding;
  dd.cxDlg = cxRecodeDlg;
  dd.cyDlg = cyRecodeDlg;

  iResult = ThemedDialogBoxParam(
              g_hInstance,
              MAKEINTRESOURCE(IDD_RECODE),
              hwnd,
              SelectEncodingDlgProc,
              (LPARAM)&dd);

  cxRecodeDlg = dd.cxDlg;
  cyRecodeDlg = dd.cyDlg;

  if (iResult == IDOK) {
    *pidREncoding = dd.idEncoding;
    return(TRUE);
  }
  else
    return(FALSE);

}


//=============================================================================
//
//  SelectDefLineEndingDlgProc()
//
//  Controls: 100 Combo
//            IDC_CONSISTENTEOLS
//            IDC_AUTOSTRIPBLANKS
//
INT_PTR CALLBACK SelectDefLineEndingDlgProc(HWND hwnd,UINT umsg,WPARAM wParam,LPARAM lParam)
{
  static int *piOption;

  switch(umsg)
  {
    case WM_INITDIALOG:
      {
        int i;
        WCHAR wch[128];

        piOption = (int*)lParam;

        // Load options
        for (i = 0; i < 3; i++) {
          GetString(IDS_EOLMODENAME0+i,wch,COUNTOF(wch));
          SendDlgItemMessage(hwnd,100,CB_ADDSTRING,0,(LPARAM)wch);
        }

        SendDlgItemMessage(hwnd,100,CB_SETCURSEL,(WPARAM)*piOption,0);
        SendDlgItemMessage(hwnd,100,CB_SETEXTENDEDUI,TRUE,0);

        if (bFixLineEndings)
          CheckDlgButton(hwnd,IDC_CONSISTENTEOLS,BST_CHECKED);

        if (bAutoStripBlanks)
          CheckDlgButton(hwnd,IDC_AUTOSTRIPBLANKS, BST_CHECKED);

        CenterDlgInParent(hwnd);
      }
      return TRUE;


    case WM_COMMAND:
      switch(LOWORD(wParam))
      {
        case IDOK: {
            *piOption = (int)SendDlgItemMessage(hwnd,100,CB_GETCURSEL,0,0);
            bFixLineEndings = (IsDlgButtonChecked(hwnd,IDC_CONSISTENTEOLS) == BST_CHECKED) ? 1 : 0;
            bAutoStripBlanks = (IsDlgButtonChecked(hwnd,IDC_AUTOSTRIPBLANKS) == BST_CHECKED) ? 1 : 0;
            EndDialog(hwnd,IDOK);
          }
          break;

        case IDCANCEL:
          EndDialog(hwnd,IDCANCEL);
          break;
      }
      return TRUE;
  }
  return FALSE;
}


//=============================================================================
//
//  SelectDefLineEndingDlg()
//
BOOL SelectDefLineEndingDlg(HWND hwnd,int *iOption)
{

  INT_PTR iResult;

  iResult = ThemedDialogBoxParam(
              g_hInstance,
              MAKEINTRESOURCE(IDD_DEFEOLMODE),
              hwnd,
              SelectDefLineEndingDlgProc,
              (LPARAM)iOption);

  return (iResult == IDOK) ? TRUE : FALSE;

}


//=============================================================================
//
//  InfoBoxDlgProc()
//
//
typedef struct _infobox {
  LPWSTR lpstrMessage;
  LPWSTR lpstrSetting;
  BOOL   bDisableCheckBox;
} INFOBOX, *LPINFOBOX;

INT_PTR CALLBACK InfoBoxDlgProc(HWND hwnd,UINT umsg,WPARAM wParam,LPARAM lParam)
{
  LPINFOBOX lpib;

  switch(umsg)
  {
    case WM_INITDIALOG:
      lpib = (LPINFOBOX)lParam;
      SetWindowLongPtr(hwnd,DWLP_USER,(LONG_PTR)lParam);
      SendDlgItemMessage(hwnd,IDC_INFOBOXICON,STM_SETICON,
        (WPARAM)LoadIcon(NULL,IDI_EXCLAMATION),0);
      SetDlgItemText(hwnd,IDC_INFOBOXTEXT,lpib->lpstrMessage);
      if (lpib->bDisableCheckBox)
        EnableWindow(GetDlgItem(hwnd,IDC_INFOBOXCHECK),FALSE);
      LocalFree(lpib->lpstrMessage);
      CenterDlgInParent(hwnd);
      return TRUE;

    case WM_COMMAND:
      switch(LOWORD(wParam))
      {
        case IDOK:
        case IDCANCEL:
        case IDYES:
        case IDNO:
          lpib = (LPINFOBOX)GetWindowLongPtr(hwnd,DWLP_USER);
          if (IsDlgButtonChecked(hwnd,IDC_INFOBOXCHECK))
            IniSetInt(L"Suppressed Messages",lpib->lpstrSetting,1);
          EndDialog(hwnd,LOWORD(wParam));
          break;
      }
      return TRUE;
  }
  return FALSE;
}


//=============================================================================
//
//  InfoBox()
//
//
extern WCHAR szIniFile[MAX_PATH_LONG];

INT_PTR InfoBox(int iType,LPCWSTR lpstrSetting,int uidMessage,...)
{

  HWND hwnd;
  int idDlg = IDD_INFOBOX;
  INFOBOX ib;
  WCHAR wchFormat[512];
  int iMode;

  iMode = IniGetInt(L"Suppressed Messages",lpstrSetting,0);

  if (lstrlen(lpstrSetting) > 0 && iMode == 1)
    return (iType == MBYESNO) ? IDYES : IDOK;

  if (!GetString(uidMessage,wchFormat,COUNTOF(wchFormat)))
    return(-1);

  ib.lpstrMessage = LocalAlloc(LPTR,1024 * sizeof(WCHAR));
  if (NULL == ib.lpstrMessage) {
    Err_Capture(ERROR_NOT_ENOUGH_MEMORY);
    return(-1);
  }
  wvsprintf(ib.lpstrMessage,wchFormat,(LPVOID)((PUINT_PTR)&uidMessage + 1));
  ib.lpstrSetting = (LPWSTR)lpstrSetting;
  ib.bDisableCheckBox = (lstrlen(szIniFile) == 0 || lstrlen(lpstrSetting) == 0 || iMode == 2) ? TRUE : FALSE;

  if (iType == MBYESNO)
    idDlg = IDD_INFOBOX2;
  else if (iType == MBOKCANCEL)
    idDlg = IDD_INFOBOX3;

  if (!(hwnd = GetFocus()))
    hwnd = hwndMain;

  MessageBeep(MB_ICONEXCLAMATION);

  return ThemedDialogBoxParam(
           g_hInstance,
           MAKEINTRESOURCE(idDlg),
           hwnd,
           InfoBoxDlgProc,
           (LPARAM)&ib);

}



//  End of Dialogs.c
