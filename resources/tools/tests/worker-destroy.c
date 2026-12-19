// uses: Worker.c
//
// WorkerPool lifecycle edge cases: NULL-safe APIs, create clamping, submit
// validation, and Destroy discarding queued jobs while letting a running job
// finish.

#include "unit_test.h"
#include "Worker.h"

static HANDLE g_startedEvent;
static HANDLE g_releaseEvent;
static HANDLE g_destroyDone;
static volatile LONG g_runningDone;
static volatile LONG g_queuedDone;
static volatile LONG g_destroyResult;

static void BlockingJob(void *context)
{
  (void)context;
  SetEvent(g_startedEvent);
  WaitForSingleObject(g_releaseEvent,15000);
  InterlockedIncrement(&g_runningDone);
}

static void QueuedJob(void *context)
{
  (void)context;
  InterlockedIncrement(&g_queuedDone);
}

static DWORD WINAPI DestroyThreadProc(LPVOID param)
{
  WORKERPOOL *pool = (WORKERPOOL *)param;
  WorkerPool_Destroy(pool);
  SetEvent(g_destroyDone);
  return 0;
}

int wmain(void)
{
  WORKERPOOL *pool;
  HANDLE destroyThread;
  DWORD waitResult;
  int i;

  WorkerPool_Wait(NULL);
  WorkerPool_Destroy(NULL);
  Check(!WorkerPool_Submit(NULL,QueuedJob,NULL),
        L"submit into a NULL pool fails");
  Check(!WorkerPool_Submit(NULL,NULL,NULL),
        L"NULL job and pool fails");
  Check(TRUE,L"NULL wait and destroy are safe");

  pool = WorkerPool_Create(0);
  Check(pool != NULL,L"zero requested threads falls back to a usable pool");
  Check(!WorkerPool_Submit(pool,NULL,NULL),
        L"submit with a NULL function fails");
  Check(WorkerPool_Submit(pool,QueuedJob,NULL),
        L"submit a job into the fallback pool");
  WorkerPool_Wait(pool);
  Check(g_queuedDone == 1,L"fallback pool ran the job once");
  WorkerPool_Destroy(pool);

  g_startedEvent = CreateEventW(NULL,TRUE,FALSE,NULL);
  g_releaseEvent = CreateEventW(NULL,TRUE,FALSE,NULL);
  g_destroyDone = CreateEventW(NULL,TRUE,FALSE,NULL);
  g_runningDone = 0;
  g_queuedDone = 0;
  g_destroyResult = 0;

  pool = WorkerPool_Create(1);
  Check(pool != NULL,L"single-thread pool created");
  Check(WorkerPool_Submit(pool,BlockingJob,NULL),
        L"blocking job submitted");
  waitResult = WaitForSingleObject(g_startedEvent,5000);
  Check(waitResult == WAIT_OBJECT_0,L"blocking job started");

  for (i = 0; i < 8; i++)
    WorkerPool_Submit(pool,QueuedJob,NULL);

  destroyThread = CreateThread(NULL,0,DestroyThreadProc,pool,0,NULL);
  Check(destroyThread != NULL,L"destroy thread started");
  Sleep(100);
  Check(g_runningDone == 0 && g_queuedDone == 0,
        L"destroy waits for the running job and discards the queue");
  Check(WaitForSingleObject(g_destroyDone,0) == WAIT_TIMEOUT,
        L"destroy is still waiting while the job is blocked");

  SetEvent(g_releaseEvent);
  waitResult = WaitForSingleObject(g_destroyDone,10000);
  Check(waitResult == WAIT_OBJECT_0,L"destroy finishes after the running job");
  if (destroyThread != NULL) {
    WaitForSingleObject(destroyThread,5000);
    CloseHandle(destroyThread);
  }
  Check(g_runningDone == 1,L"the running job was allowed to complete");
  Check(g_queuedDone == 0,L"queued jobs were never started");

  pool = WorkerPool_Create(1000);
  Check(pool != NULL,L"large thread request is clamped and still creates a pool");
  WorkerPool_Destroy(pool);

  CloseHandle(g_startedEvent);
  CloseHandle(g_releaseEvent);
  CloseHandle(g_destroyDone);
  return UnitFinish();
}
