/******************************************************************************
*
* Notepad2-mod
*
* Worker.h
*   Background worker pool and the shared instance used by the application
*
* See README.md for more information about this source code.
* See LICENSE for details about distribution and modification.
*
******************************************************************************/

#ifndef NOTEPAD2_WORKER_H
#define NOTEPAD2_WORKER_H

#include <windows.h>

typedef struct WORKERPOOL WORKERPOOL;

// Runs on a pool thread. The context belongs to the caller; a job is never
// cancelled once it started, so the context must stay valid until the job
// returns. Jobs must not touch windows, GDI objects or Scintilla directly;
// post results to the UI thread instead.
typedef void (*WORKERPROC)(void *pvContext);

WORKERPOOL *WorkerPool_Create(UINT cThreads);
BOOL        WorkerPool_Submit(WORKERPOOL *pool, WORKERPROC pfnWork, void *pvContext);
void        WorkerPool_Wait(WORKERPOOL *pool);
void        WorkerPool_Destroy(WORKERPOOL *pool);

// Shared pool of two threads, created on first use and destroyed when the
// application shuts down. Do not use it after WorkerPool_ShutdownShared().
WORKERPOOL *WorkerPool_GetShared(void);
void        WorkerPool_ShutdownShared(void);

#endif // NOTEPAD2_WORKER_H
