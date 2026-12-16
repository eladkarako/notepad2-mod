/******************************************************************************
*
* Notepad2-mod
*
* Worker.c
*   Bounded background worker pool with a FIFO job queue
*
* See README.md for more information about this source code.
* See LICENSE for details about distribution and modification.
*
******************************************************************************/

#include <windows.h>
#include "Worker.h"


typedef struct tagWORKERJOB
{
  WORKERPROC pfnWork;
  void *pvContext;
  struct tagWORKERJOB *pNext;
} WORKERJOB, *LPWORKERJOB;


struct WORKERPOOL
{
  SRWLOCK lock;
  CONDITION_VARIABLE workReady;   // signalled when a job is queued
  CONDITION_VARIABLE idle;        // signalled when the queue drains
  LPWORKERJOB pHead;
  LPWORKERJOB pTail;
  UINT cThreads;
  UINT cRunning;
  BOOL bStopping;
  HANDLE *phThreads;
};


//=============================================================================
//
//  WorkerThread()
//
//  Pops one job at a time; the queue lock is never held while a job runs.
//
static DWORD WINAPI WorkerThread(LPVOID lpParam)
{
  WORKERPOOL *pool = (WORKERPOOL *)lpParam;

  for (;;)
  {
    LPWORKERJOB pJob;

    AcquireSRWLockExclusive(&pool->lock);
    while (pool->pHead == NULL && !pool->bStopping)
      SleepConditionVariableSRW(&pool->workReady,&pool->lock,INFINITE,0);

    if (pool->bStopping) {
      ReleaseSRWLockExclusive(&pool->lock);
      break;
    }

    pJob = pool->pHead;
    pool->pHead = pJob->pNext;
    if (pool->pHead == NULL)
      pool->pTail = NULL;
    pool->cRunning++;
    ReleaseSRWLockExclusive(&pool->lock);

    pJob->pfnWork(pJob->pvContext);
    HeapFree(GetProcessHeap(),0,pJob);

    AcquireSRWLockExclusive(&pool->lock);
    pool->cRunning--;
    if (pool->cRunning == 0 && pool->pHead == NULL)
      WakeAllConditionVariable(&pool->idle);
    ReleaseSRWLockExclusive(&pool->lock);
  }

  return 0;
}


//=============================================================================
//
//  WorkerPool_Create()
//
//  cThreads is clamped to 1..64. When not a single thread can be started the
//  pool is not created and the caller keeps running without background work.
//
WORKERPOOL *WorkerPool_Create(UINT cThreads)
{
  WORKERPOOL *pool;
  UINT i;

  if (cThreads == 0)
    cThreads = 2;
  if (cThreads > 64)
    cThreads = 64;

  pool = (WORKERPOOL *)HeapAlloc(GetProcessHeap(),HEAP_ZERO_MEMORY,sizeof(WORKERPOOL));
  if (pool == NULL)
    return NULL;

  pool->phThreads = (HANDLE *)HeapAlloc(GetProcessHeap(),
      HEAP_ZERO_MEMORY,cThreads * sizeof(HANDLE));
  if (pool->phThreads == NULL) {
    HeapFree(GetProcessHeap(),0,pool);
    return NULL;
  }

  InitializeSRWLock(&pool->lock);
  InitializeConditionVariable(&pool->workReady);
  InitializeConditionVariable(&pool->idle);
  pool->cThreads = 0;

  for (i = 0; i < cThreads; i++) {
    pool->phThreads[i] = CreateThread(NULL,0,WorkerThread,pool,0,NULL);
    if (pool->phThreads[i] == NULL)
      break;
    pool->cThreads = i + 1;
  }

  if (pool->cThreads == 0) {
    HeapFree(GetProcessHeap(),0,pool->phThreads);
    HeapFree(GetProcessHeap(),0,pool);
    return NULL;
  }

  // Fewer threads than requested is not fatal: the queue still runs.
  return pool;
}


//=============================================================================
//
//  WorkerPool_Submit()
//
//  The job context is owned by the caller and is never freed by the pool.
//
BOOL WorkerPool_Submit(WORKERPOOL *pool, WORKERPROC pfnWork, void *pvContext)
{
  LPWORKERJOB pJob;

  if (pool == NULL || pfnWork == NULL)
    return FALSE;

  pJob = (LPWORKERJOB)HeapAlloc(GetProcessHeap(),0,sizeof(WORKERJOB));
  if (pJob == NULL)
    return FALSE;

  pJob->pfnWork = pfnWork;
  pJob->pvContext = pvContext;
  pJob->pNext = NULL;

  AcquireSRWLockExclusive(&pool->lock);
  if (pool->bStopping) {
    ReleaseSRWLockExclusive(&pool->lock);
    HeapFree(GetProcessHeap(),0,pJob);
    return FALSE;
  }
  if (pool->pTail != NULL)
    pool->pTail->pNext = pJob;
  else
    pool->pHead = pJob;
  pool->pTail = pJob;
  WakeConditionVariable(&pool->workReady);
  ReleaseSRWLockExclusive(&pool->lock);

  return TRUE;
}


//=============================================================================
//
//  WorkerPool_Wait()
//
//  Waits until every submitted job has finished. Used by tests and by
//  shutdown paths that must not outlive the threads.
//
void WorkerPool_Wait(WORKERPOOL *pool)
{
  if (pool == NULL)
    return;

  AcquireSRWLockExclusive(&pool->lock);
  while (pool->pHead != NULL || pool->cRunning != 0)
    SleepConditionVariableSRW(&pool->idle,&pool->lock,INFINITE,0);
  ReleaseSRWLockExclusive(&pool->lock);
}


//=============================================================================
//
//  WorkerPool_Destroy()
//
//  Queued jobs are discarded without running; a job that is already running
//  is allowed to finish before its thread is joined.
//
void WorkerPool_Destroy(WORKERPOOL *pool)
{
  LPWORKERJOB pJob;
  UINT i;

  if (pool == NULL)
    return;

  AcquireSRWLockExclusive(&pool->lock);
  pool->bStopping = TRUE;
  pJob = pool->pHead;
  pool->pHead = NULL;
  pool->pTail = NULL;
  WakeAllConditionVariable(&pool->workReady);
  ReleaseSRWLockExclusive(&pool->lock);

  while (pJob != NULL) {
    LPWORKERJOB pNext = pJob->pNext;
    HeapFree(GetProcessHeap(),0,pJob);
    pJob = pNext;
  }

  for (i = 0; i < pool->cThreads; i++) {
    if (pool->phThreads[i] != NULL) {
      WaitForSingleObject(pool->phThreads[i],INFINITE);
      CloseHandle(pool->phThreads[i]);
    }
  }

  HeapFree(GetProcessHeap(),0,pool->phThreads);
  HeapFree(GetProcessHeap(),0,pool);
}


//=============================================================================
//
//  Shared pool
//
static INIT_ONCE g_sharedOnce = INIT_ONCE_STATIC_INIT;
static WORKERPOOL *g_sharedPool = NULL;

static BOOL CALLBACK WorkerPool_InitShared(PINIT_ONCE pInitOnce,PVOID pvParam,PVOID *ppvContext)
{
  (void)pInitOnce;
  (void)pvParam;
  (void)ppvContext;

  g_sharedPool = WorkerPool_Create(2);
  return TRUE;
}

WORKERPOOL *WorkerPool_GetShared(void)
{
  InitOnceExecuteOnce(&g_sharedOnce,WorkerPool_InitShared,NULL,NULL);
  return g_sharedPool;
}

void WorkerPool_ShutdownShared(void)
{
  if (g_sharedPool != NULL) {
    WorkerPool_Destroy(g_sharedPool);
    g_sharedPool = NULL;
  }
}
