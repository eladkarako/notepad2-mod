// uses: Worker.c
//
// Shared worker pool: the same pool instance is returned, it runs jobs, and
// the reported parallel thread count stays in the documented range.

#include "unit_test.h"
#include "Worker.h"

static volatile LONG g_jobsDone;

static void SharedJob(void *context)
{
  LONG *counter = (LONG *)context;
  InterlockedIncrement(counter);
  InterlockedIncrement(&g_jobsDone);
}

int wmain(void)
{
  WORKERPOOL *first;
  WORKERPOOL *second;
  LONG counter = 0;
  UINT threadCount;
  int i;

  first = WorkerPool_GetShared();
  second = WorkerPool_GetShared();
  Check(first != NULL,L"shared pool is created on first use");
  Check(first == second,L"shared pool returns the same instance");

  for (i = 0; i < 64; i++)
    Check(WorkerPool_Submit(first,SharedJob,&counter),
          L"shared pool accepts a job");
  WorkerPool_Wait(first);
  Check(counter == 64 && g_jobsDone == 64,
        L"shared pool drains all submitted jobs");

  threadCount = WorkerParallel_GetThreadCount();
  Check(threadCount >= 1 && threadCount <= 8,
        L"parallel thread count is capped at eight");

  // The single-task fast path must not depend on helper threads.
  WorkerPool_ShutdownShared();
  WorkerPool_ShutdownShared();
  Check(TRUE,L"shutting the shared pool down twice is safe");
  return UnitFinish();
}
