// Base64 encode/decode integration test.
//
// Verifies the Edit > Special commands on the real editor: standard encoding,
// decoding with whitespace and the URL-safe alphabet, embedded NUL bytes,
// selection direction, empty selections and the invalid-input message box.

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include "integration_test.h"
#include "resource.h"

static BOOL ItWaitForDialogContaining(DWORD pid,const WCHAR *needle,HWND *dialog)
{
  DWORD waited = 0;

  for (;;) {
    HWND found = ItFindWindowForProcess(pid,TRUE);
    if (found != NULL && ItDialogContainsText(found,needle)) {
      *dialog = found;
      return TRUE;
    }
    if (waited >= IT_TIMEOUT_MS)
      return FALSE;
    Sleep(50);
    waited += 50;
  }
}

static BOOL ItWaitForEditorLength(HWND editor,int expected)
{
  DWORD waited = 0;

  for (;;) {
    if (ItEditorLength(editor) == expected)
      return TRUE;
    if (waited >= IT_TIMEOUT_MS)
      return FALSE;
    Sleep(50);
    waited += 50;
  }
}

int wmain(void)
{
  WCHAR application[MAX_PATH];
  WCHAR folder[MAX_PATH];
  WCHAR executable[MAX_PATH_LONG];
  PROCESS_INFORMATION process;
  HWND main = NULL;
  HWND editor = NULL;
  HWND dialog = NULL;
  BOOL ok = TRUE;

  if (!ItFindApplicationPath(application,_countof(application))) {
    wprintf(L"SKIP: application not built (set NP2_TEST_EXE to override)\n");
    return IT_EXIT_SKIP;
  }
  if (!ItCreateTestApplication(folder,_countof(folder),
        executable,_countof(executable),L"edit-base64",
        "[notepad2]\r\n[Settings]\r\nSaveSettings=0\r\n")) {
    wprintf(L"FAIL: could not prepare the test application\n");
    return 1;
  }

  if (!ItStartTestApplication(folder,executable,L"-n",&process,&main,&editor)) {
    wprintf(L"FAIL: application did not start\n");
    ItRemoveTree(folder);
    return 1;
  }

  ItSetEditorText(editor,"Hello, World!");
  ok &= Expect(ItWaitForEditorTextEquals(editor,"Hello, World!"),
               L"editor accepts text to encode");
  ItSelectAll(editor);
  ItSendCommand(main,IDM_EDIT_BASE64ENCODE);
  ok &= Expect(ItWaitForEditorTextEquals(editor,"SGVsbG8sIFdvcmxkIQ=="),
               L"Base64 encode produces standard output");
  ok &= Expect(ItEditorSelectionStart(editor) == 0 &&
               ItEditorSelectionEnd(editor) == 20,
               L"Base64 encode selects the encoded text");

  ItSendCommand(main,IDM_EDIT_BASE64DECODE);
  ok &= Expect(ItWaitForEditorTextEquals(editor,"Hello, World!"),
               L"Base64 decode restores the original text");
  ok &= Expect(ItEditorSelectionStart(editor) == 0 &&
               ItEditorSelectionEnd(editor) == 13,
               L"Base64 decode selects the decoded text");

  ItSetEditorText(editor,"SGVsbG8s\r\n IFdvcmxk\tIQ");
  ok &= Expect(ItWaitForEditorTextEquals(editor,"SGVsbG8s\r\n IFdvcmxk\tIQ"),
               L"editor accepts Base64 with whitespace and no padding");
  ItSelectAll(editor);
  ItSendCommand(main,IDM_EDIT_BASE64DECODE);
  ok &= Expect(ItWaitForEditorTextEquals(editor,"Hello, World!"),
               L"Base64 decode ignores whitespace and missing padding");

  ItSetEditorText(editor,"AP-A");
  ok &= Expect(ItWaitForEditorTextEquals(editor,"AP-A"),
               L"editor accepts URL-safe Base64");
  ItSelectAll(editor);
  ItSendCommand(main,IDM_EDIT_BASE64DECODE);
  ok &= Expect((int)SendMessageW(editor,SCI_GETLENGTH,0,0) == 3,
               L"Base64 decode produces three raw bytes");
  ok &= Expect(ItEditorSelectionStart(editor) == 0 &&
               ItEditorSelectionEnd(editor) == 3,
               L"Base64 decode selects the raw bytes");
  ItSendCommand(main,IDM_EDIT_BASE64ENCODE);
  ok &= Expect(ItWaitForEditorTextEquals(editor,"AP+A"),
               L"Base64 encode of decoded bytes restores standard output");

  ItSetEditorText(editor,"ab");
  ok &= Expect(ItWaitForEditorTextEquals(editor,"ab"),
               L"editor resets for selection direction check");
  ItEditorSetSelection(editor,2,0);
  ItSendCommand(main,IDM_EDIT_BASE64ENCODE);
  ok &= Expect(ItWaitForEditorTextEquals(editor,"YWI="),
               L"Base64 encode works with a backwards selection");
  ok &= Expect(SendMessageW(editor,SCI_GETCURRENTPOS,0,0) == 0 &&
               SendMessageW(editor,SCI_GETANCHOR,0,0) == 4,
               L"Base64 encode preserves the selection direction");

  // Large selections are encoded and decoded on the worker pool. The command
  // returns before the result is applied; the editor length changes only after
  // the posted completion is handled.
  {
    const int bigLength = 70000;
    const int bigEncodedLength = 93336;
    char *big = (char *)malloc((size_t)bigLength + 1);
    BOOL bigOk = big != NULL;

    if (bigOk) {
      memset(big,'A',(size_t)bigLength);
      big[bigLength] = '\0';
      ItSetEditorText(editor,big);
      bigOk = ItWaitForEditorLength(editor,bigLength);
    }
    ok &= Expect(bigOk,L"editor accepts a large selection for background Base64");
    if (bigOk) {
      ItSelectAll(editor);
      ItSendCommand(main,IDM_EDIT_BASE64ENCODE);
      ok &= Expect(ItWaitForEditorLength(editor,bigEncodedLength),
                   L"large Base64 encode completes on the worker pool");
      ok &= Expect(ItEditorSelectionStart(editor) == 0 &&
                   ItEditorSelectionEnd(editor) == bigEncodedLength &&
                   SendMessageW(editor,SCI_GETCHARAT,0,0) == 'Q' &&
                   SendMessageW(editor,SCI_GETCHARAT,3,0) == 'B',
                   L"large Base64 encode result is selected and valid");
      ItSendCommand(main,IDM_EDIT_BASE64DECODE);
      ok &= Expect(ItWaitForEditorLength(editor,bigLength),
                   L"large Base64 decode completes on the worker pool");
      ok &= Expect(ItEditorSelectionStart(editor) == 0 &&
                   ItEditorSelectionEnd(editor) == bigLength &&
                   SendMessageW(editor,SCI_GETCHARAT,0,0) == 'A' &&
                   SendMessageW(editor,SCI_GETCHARAT,bigLength - 1,0) == 'A',
                   L"large Base64 decode restores the selected data");
    }
    free(big);
  }

  ItSetEditorText(editor,"!!");
  ok &= Expect(ItWaitForEditorTextEquals(editor,"!!"),
               L"editor accepts invalid Base64 input");
  ItSelectAll(editor);
  ItPostCommand(main,IDM_EDIT_BASE64DECODE);
  ok &= Expect(ItWaitForDialogContaining(process.dwProcessId,
                 L"not valid Base64", &dialog),
               L"invalid Base64 reports an error dialog");
  if (dialog != NULL) {
    ok &= Expect(ItCloseDialog(dialog,IDOK),L"error dialog closes");
    dialog = NULL;
  }
  ok &= Expect(ItEditorTextEquals(editor,"!!"),
               L"invalid Base64 leaves the text unchanged");

  ItSetEditorText(editor,"zz");
  ok &= Expect(ItWaitForEditorTextEquals(editor,"zz"),
               L"editor resets for empty selection check");
  ItEditorSetCaret(editor,0);
  ItSendCommand(main,IDM_EDIT_BASE64ENCODE);
  ItSendCommand(main,IDM_EDIT_BASE64DECODE);
  ok &= Expect(ItEditorTextEquals(editor,"zz"),
               L"Base64 commands ignore an empty selection");

  ok &= Expect(ItCloseApplicationDiscard(&process,main),
               L"application closes cleanly");
  ItRemoveTree(folder);
  return ItFinish();
}
