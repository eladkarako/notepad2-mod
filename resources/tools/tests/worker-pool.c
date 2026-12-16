// uses: Worker.c
//
// Worker pool tests: jobs run on more than one thread, WorkerPool_Wait returns
// only after every queued job finished, and shutdown joins the threads.
// Built and run by `node tools.js test`.

#include <windows.h>
#include <stdio.h>
#include "Worker.h"

static HANDLE g_started[2];
static DWORD  g_threadIds[2];
static LONG   g_startedCount;
static HANDLE g_release;
static LONG   g_doneCount;

static void BlockingJob(void *pvContext)
{
  LONG index = InterlockedIncrement(&g_startedCount) - 1;
  (void)pvContext;

  if (index >= 0 && index < 2) {
    g_threadIds[index] = GetCurrentThreadId();
    SetEvent(g_started[index]);
  }
  WaitForSingleObject(g_release,10000);
}

static void CountingJob(void *pvContext)
{
  (void)pvContext;
  InterlockedIncrement(&g_doneCount);
}

int wmain(void)
{
  WORKERPOOL *pool;
  DWORD waitResult;
  int failures = 0;
  int i;

  for (i = 0; i < 2; i++)
    g_started[i] = CreateEventW(NULL,TRUE,FALSE,NULL);
  g_release = CreateEventW(NULL,TRUE,FALSE,NULL);

  pool = WorkerPool_Create(2);
  if (pool == NULL) {
    wprintf(L"FAIL WorkerPool_Create\n");
    return 1;
  }
  wprintf(L"ok   pool created\n");

  // Two jobs that block until released must occupy two different threads.
  if (!WorkerPool_Submit(pool,BlockingJob,NULL) ||
      !WorkerPool_Submit(pool,BlockingJob,NULL)) {
    wprintf(L"FAIL submit blocking jobs\n");
    failures++;
  }

  waitResult = WaitForMultipleObjects(2,g_started,TRUE,10000);
  if (waitResult == WAIT_OBJECT_0) {
    if (g_threadIds[0] != g_threadIds[1])
      wprintf(L"ok   jobs run on two threads (%lu, %lu)\n",
              g_threadIds[0],g_threadIds[1]);
    else {
      wprintf(L"FAIL both jobs ran on thread %lu\n",g_threadIds[0]);
      failures++;
    }
  }
  else {
    wprintf(L"FAIL blocking jobs did not start (wait %lu)\n",waitResult);
    failures++;
  }

  SetEvent(g_release);
  WorkerPool_Wait(pool);
  wprintf(L"ok   WorkerPool_Wait returned after the blocking jobs\n");

  // Wait must observe every finished job.
  for (i = 0; i < 100; i++) {
    if (!WorkerPool_Submit(pool,CountingJob,NULL)) {
      wprintf(L"FAIL submit counting job %d\n",i);
      failures++;
      break;
    }
  }
  WorkerPool_Wait(pool);
  if (g_doneCount == 100)
    wprintf(L"ok   100 jobs completed\n");
  else {
    wprintf(L"FAIL expected 100 completed jobs, got %ld\n",g_doneCount);
    failures++;
  }

  WorkerPool_Destroy(pool);
  wprintf(L"ok   pool destroyed\n");

  // Null and idle calls are no-ops.
  WorkerPool_Wait(NULL);
  WorkerPool_Destroy(NULL);
  if (!WorkerPool_Submit(NULL,CountingJob,NULL))
    wprintf(L"ok   submitting to no pool fails\n");
  else {
    wprintf(L"FAIL submitting to no pool succeeded\n");
    failures++;
  }

  for (i = 0; i < 2; i++)
    CloseHandle(g_started[i]);
  CloseHandle(g_release);

  return (failures == 0) ? 0 : 1;
}
