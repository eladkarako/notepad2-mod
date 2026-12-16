//=============================================================================
//
//  Error.h
//
//  A small, anyhow-style error chain for the application layer.
//
//  Win32 reports failures as a DWORD from GetLastError(). That is not enough
//  to explain *what* the program was doing, and the code is easy to lose
//  because any Win32 call in a cleanup path overwrites it. This module keeps
//  the root cause plus a chain of human-readable contexts in thread-local
//  storage so the eventual message box can say:
//
//      Saving "C:\notes.txt"
//      The process cannot access the file because it is being used by
//      another process. (32)
//
//  The chain is deliberately small and allocation-free: every frame is a
//  fixed buffer, so recording an error can never fail.
//
//=============================================================================

#ifndef NP2_ERROR_H
#define NP2_ERROR_H

#include <windows.h>

#define NP2_ERROR_CONTEXTS   8
#define NP2_ERROR_CONTEXT_MAX 256

// Forget the previous error. Call at the start of an operation.
void  Err_Clear(void);

BOOL  Err_Occurred(void);

// Root cause code, or 0 when no code was captured. Used to hand a failure
// from a worker thread to the UI thread, where the chain is not available.
DWORD Err_GetCode(void);

// Root cause. Err_Capture() takes an explicit code so the caller can call
// GetLastError() before cleanup clobbers it; Err_CaptureLastError() reads the
// current thread's last error.
void  Err_Capture(DWORD dwError);
void  Err_CaptureLastError(void);

// Add one frame to the chain, innermost last. Err_ContextLastError() also
// captures the current last error as the root cause.
void  Err_Context(LPCWSTR pszMessage);
void  Err_ContextFormat(LPCWSTR pszFormat,...);
void  Err_ContextLastError(LPCWSTR pszFormat,...);

// Format the chain, outermost frame first and the trailing cause last, one
// frame per line. Returns FALSE when there is nothing to report.
BOOL  Err_Describe(LPWSTR pszBuffer,size_t cchBuffer);

#endif // NP2_ERROR_H
