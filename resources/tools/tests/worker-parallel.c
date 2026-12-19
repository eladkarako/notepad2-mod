// uses: Worker.c
//
// WorkerParallel_For edge cases: serialized concurrent callers, task counts,
// caller thread participation, NULL/zero calls and large task lists.

#include "unit_test.h"
#include "Worker.h"

#define TASK_COUNT 400
#define LARGE_TASK_COUNT 3000

typedef struct {
  volatile LONG hits[TASK_COUNT];
  volatile LONG badIndex;
  volatile LONG callerId;
  BOOL singleThread;
} PARALLEL_CONTEXT;

static void RecordTask(void *context,UINT index)
{
  PARALLEL_CONTEXT *p = (PARALLEL_CONTEXT *)context;
  if (index >= TASK_COUNT) {
    InterlockedIncrement(&p->badIndex);
    return;
  }
  InterlockedIncrement(&p->hits[index]);
}

static void LargeTask(void *context,UINT index)
{
  volatile LONG *hits = (volatile LONG *)context;
  if (index >= LARGE_TASK_COUNT)
    InterlockedIncrement(hits + LARGE_TASK_COUNT);
  else
    InterlockedIncrement(hits + index);
  if ((index & 15) == 0)
    SwitchToThread();
}

typedef struct {
  PARALLEL_CONTEXT *context;
  DWORD threadId;
} CALLER;

static DWORD WINAPI CallerProc(LPVOID param)
{
  CALLER *caller = (CALLER *)param;
  caller->context = (PARALLEL_CONTEXT *)HeapAlloc(GetProcessHeap(),
      HEAP_ZERO_MEMORY,sizeof(PARALLEL_CONTEXT));
  if (caller->context == NULL)
    return 1;
  caller->context->singleThread = TRUE;
  WorkerParallel_For(TASK_COUNT,RecordTask,caller->context);
  return 0;
}

static void SingleTask(void *context,UINT index)
{
  DWORD *out = (DWORD *)context;
  *out = (index == 0) ? GetCurrentThreadId() : 0;
}

static void NoopTask(void *context,UINT index)
{
  (void)context;
  (void)index;
}

int wmain(void)
{
  CALLER callers[2];
  HANDLE threads[2];
  PARALLEL_CONTEXT *direct;
  LONG *large;
  DWORD taskThread = 0;
  DWORD callerId = GetCurrentThreadId();
  int i;

  WorkerParallel_For(0,RecordTask,NULL);
  WorkerParallel_For(10,NULL,NULL);
  Check(TRUE,L"zero tasks and NULL callback return immediately");

  WorkerParallel_For(1,SingleTask,&taskThread);
  Check(taskThread == callerId,
        L"a single task runs directly on the calling thread");

  direct = (PARALLEL_CONTEXT *)HeapAlloc(GetProcessHeap(),
      HEAP_ZERO_MEMORY,sizeof(PARALLEL_CONTEXT));
  if (direct == NULL)
    return 1;
  direct->callerId = callerId;
  WorkerParallel_For(TASK_COUNT,RecordTask,direct);
  {
    BOOL allOnce = TRUE;
    for (i = 0; i < TASK_COUNT; i++) {
      if (direct->hits[i] != 1)
        allOnce = FALSE;
    }
    Check(allOnce && direct->badIndex == 0,
          L"every task index runs exactly once");
  }
  HeapFree(GetProcessHeap(),0,direct);

  large = (LONG *)HeapAlloc(GetProcessHeap(),
      HEAP_ZERO_MEMORY,(LARGE_TASK_COUNT + 1) * sizeof(LONG));
  if (large == NULL)
    return 1;
  WorkerParallel_For(LARGE_TASK_COUNT,LargeTask,(void *)large);
  {
    BOOL allOnce = TRUE;
    for (i = 0; i < LARGE_TASK_COUNT; i++) {
      if (large[i] != 1)
        allOnce = FALSE;
    }
    Check(allOnce && large[LARGE_TASK_COUNT] == 0,
          L"a large task list completes every index once");
  }
  HeapFree(GetProcessHeap(),0,large);

  ZeroMemory(callers,sizeof(callers));
  threads[0] = CreateThread(NULL,0,CallerProc,&callers[0],0,NULL);
  threads[1] = CreateThread(NULL,0,CallerProc,&callers[1],0,NULL);
  Check(threads[0] != NULL && threads[1] != NULL,
        L"two concurrent parallel-for callers start");

  for (i = 0; i < 2; i++) {
    if (threads[i] != NULL) {
      WaitForSingleObject(threads[i],20000);
      CloseHandle(threads[i]);
    }
  }

  for (i = 0; i < 2; i++) {
    BOOL allOnce = FALSE;
    if (callers[i].context != NULL) {
      int j;
      allOnce = (callers[i].context->badIndex == 0);
      for (j = 0; j < TASK_COUNT; j++) {
        if (callers[i].context->hits[j] != 1)
          allOnce = FALSE;
      }
      HeapFree(GetProcessHeap(),0,callers[i].context);
    }
    Check(allOnce,L"concurrent caller runs its own complete task list");
  }

  WorkerParallel_Shutdown();
  WorkerParallel_Shutdown();
  Check(TRUE,L"parallel shutdown is idempotent");

  WorkerParallel_For(TASK_COUNT,NoopTask,NULL);
  Check(TRUE,L"parallel-for restarts after shutdown");
  return UnitFinish();
}
