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


#define WORKER_PARALLEL_MAX_THREADS 8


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
  WorkerParallel_Shutdown();
}


//=============================================================================
//
//  Data-parallel team
//
//  One job is active at a time; the caller and up to
//  WORKER_PARALLEL_MAX_THREADS - 1 persistent helpers pull task indices with
//  an atomic counter. Tasks only own their index and never share mutable
//  state unless their context provides it, so the team needs no per-task lock.
//
typedef struct tagWORKERPARALLELTEAM
{
  SRWLOCK stateLock;
  CONDITION_VARIABLE work;        // helpers wait for a job or shutdown
  CONDITION_VARIABLE done;        // caller waits for all tasks
  WORKERPARALLELPROC pfnWork;
  void *pvContext;
  UINT cTasks;
  volatile LONG nextTask;
  volatile LONG cCompleted;
  BOOL bActive;
  BOOL bStopping;
  UINT cHelpers;
  HANDLE *phThreads;
} WORKERPARALLELTEAM;

static SRWLOCK g_parallelGate = SRWLOCK_INIT;
static WORKERPARALLELTEAM g_parallel;
static BOOL g_parallelReady = FALSE;

static DWORD WINAPI WorkerParallelThread(LPVOID lpParam)
{
  (void)lpParam;

  for (;;) {
    WORKERPARALLELPROC pfnWork;
    void *pvContext;
    UINT cTasks;
    UINT index;

    // Reserve exactly one task while holding the lock. A helper that found no
    // task left in the previous job may still be waking up here; it must not
    // touch nextTask after the caller starts the next job. Taking the next
    // index under the lock makes every handoff belong to the active job.
    AcquireSRWLockExclusive(&g_parallel.stateLock);
    for (;;) {
      if (g_parallel.bStopping) {
        ReleaseSRWLockExclusive(&g_parallel.stateLock);
        return 0;
      }
      if (g_parallel.bActive && (UINT)g_parallel.nextTask < g_parallel.cTasks) {
        index = (UINT)g_parallel.nextTask;
        g_parallel.nextTask = (LONG)(index + 1);
        pfnWork = g_parallel.pfnWork;
        pvContext = g_parallel.pvContext;
        cTasks = g_parallel.cTasks;
        break;
      }
      SleepConditionVariableSRW(&g_parallel.work,&g_parallel.stateLock,INFINITE,0);
    }
    ReleaseSRWLockExclusive(&g_parallel.stateLock);

    pfnWork(pvContext,index);

    if ((UINT)InterlockedIncrement(&g_parallel.cCompleted) >= cTasks) {
      AcquireSRWLockExclusive(&g_parallel.stateLock);
      WakeAllConditionVariable(&g_parallel.done);
      ReleaseSRWLockExclusive(&g_parallel.stateLock);
    }
  }
}

static UINT WorkerParallel_ComputeThreadCount(void)
{
  SYSTEM_INFO systemInfo;
  UINT cThreads;

  GetSystemInfo(&systemInfo);
  cThreads = systemInfo.dwNumberOfProcessors;
  if (cThreads < 1)
    cThreads = 1;
  if (cThreads > WORKER_PARALLEL_MAX_THREADS)
    cThreads = WORKER_PARALLEL_MAX_THREADS;
  return cThreads;
}

// Called with g_parallelGate held.
static void WorkerParallel_EnsureTeam(void)
{
  UINT cHelpers;
  UINT i;

  if (g_parallelReady)
    return;

  InitializeSRWLock(&g_parallel.stateLock);
  InitializeConditionVariable(&g_parallel.work);
  InitializeConditionVariable(&g_parallel.done);
  g_parallel.pfnWork = NULL;
  g_parallel.pvContext = NULL;
  g_parallel.cTasks = 0;
  g_parallel.nextTask = 0;
  g_parallel.cCompleted = 0;
  g_parallel.bActive = FALSE;
  g_parallel.bStopping = FALSE;
  g_parallel.cHelpers = 0;
  g_parallel.phThreads = NULL;

  cHelpers = WorkerParallel_ComputeThreadCount() - 1;
  if (cHelpers > 0) {
    g_parallel.phThreads = (HANDLE *)HeapAlloc(GetProcessHeap(),
        HEAP_ZERO_MEMORY,cHelpers * sizeof(HANDLE));
    if (g_parallel.phThreads != NULL) {
      for (i = 0; i < cHelpers; i++) {
        g_parallel.phThreads[i] = CreateThread(NULL,0,WorkerParallelThread,NULL,0,NULL);
        if (g_parallel.phThreads[i] == NULL)
          break;
        g_parallel.cHelpers = i + 1;
      }
    }
  }

  g_parallelReady = TRUE;
}

UINT WorkerParallel_GetThreadCount(void)
{
  return WorkerParallel_ComputeThreadCount();
}

void WorkerParallel_For(UINT cTasks, WORKERPARALLELPROC pfnWork, void *pvContext)
{
  UINT i;
  UINT index;

  if (cTasks == 0 || pfnWork == NULL)
    return;

  if (cTasks == 1) {
    pfnWork(pvContext,0);
    return;
  }

  AcquireSRWLockExclusive(&g_parallelGate);
  WorkerParallel_EnsureTeam();

  if (g_parallel.cHelpers == 0) {
    ReleaseSRWLockExclusive(&g_parallelGate);
    for (i = 0; i < cTasks; i++)
      pfnWork(pvContext,i);
    return;
  }

  AcquireSRWLockExclusive(&g_parallel.stateLock);
  g_parallel.pfnWork = pfnWork;
  g_parallel.pvContext = pvContext;
  g_parallel.cTasks = cTasks;
  g_parallel.nextTask = 0;
  g_parallel.cCompleted = 0;
  g_parallel.bActive = TRUE;
  WakeAllConditionVariable(&g_parallel.work);
  ReleaseSRWLockExclusive(&g_parallel.stateLock);

  for (;;) {
    AcquireSRWLockExclusive(&g_parallel.stateLock);
    if ((UINT)g_parallel.nextTask < cTasks) {
      index = (UINT)g_parallel.nextTask;
      g_parallel.nextTask = (LONG)(index + 1);
      ReleaseSRWLockExclusive(&g_parallel.stateLock);
    }
    else {
      // Everything has been claimed. Helpers may still be running the tasks
      // they reserved, so keep the job active until all of them complete.
      while ((UINT)InterlockedCompareExchange(&g_parallel.cCompleted,0,0) < cTasks)
        SleepConditionVariableSRW(&g_parallel.done,&g_parallel.stateLock,INFINITE,0);
      g_parallel.bActive = FALSE;
      WakeAllConditionVariable(&g_parallel.work);
      ReleaseSRWLockExclusive(&g_parallel.stateLock);
      break;
    }

    pfnWork(pvContext,index);
    InterlockedIncrement(&g_parallel.cCompleted);
  }

  ReleaseSRWLockExclusive(&g_parallelGate);
}

void WorkerParallel_Shutdown(void)
{
  UINT i;

  AcquireSRWLockExclusive(&g_parallelGate);
  if (g_parallelReady) {
    AcquireSRWLockExclusive(&g_parallel.stateLock);
    g_parallel.bStopping = TRUE;
    g_parallel.bActive = FALSE;
    WakeAllConditionVariable(&g_parallel.work);
    ReleaseSRWLockExclusive(&g_parallel.stateLock);

    for (i = 0; i < g_parallel.cHelpers; i++) {
      if (g_parallel.phThreads[i] != NULL) {
        WaitForSingleObject(g_parallel.phThreads[i],INFINITE);
        CloseHandle(g_parallel.phThreads[i]);
        g_parallel.phThreads[i] = NULL;
      }
    }

    if (g_parallel.phThreads != NULL)
      HeapFree(GetProcessHeap(),0,g_parallel.phThreads);

    g_parallel.cHelpers = 0;
    g_parallel.phThreads = NULL;
    g_parallel.bStopping = FALSE;
    g_parallel.bActive = FALSE;
    g_parallelReady = FALSE;
  }
  ReleaseSRWLockExclusive(&g_parallelGate);
}
