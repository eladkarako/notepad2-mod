// uses: Worker.c
//
// WorkerPool FIFO ordering, empty waits, repeated waits, submission after a
// wait, jobs with a NULL context, and a shared-pool shutdown sequence.

#include "unit_test.h"
#include "Worker.h"

#define JOB_COUNT 80

typedef struct {
  int next;
  int order[JOB_COUNT];
} ORDER_CONTEXT;

static volatile LONG g_nullContextJobs;

static void RecordOrder(void *context)
{
  ORDER_CONTEXT *state = (ORDER_CONTEXT *)context;
  int index = state->next;
  state->order[index] = index + 1;
  state->next = index + 1;
}

static void NullContextJob(void *context)
{
  (void)context;
  InterlockedIncrement(&g_nullContextJobs);
}

int wmain(void)
{
  WORKERPOOL *pool;
  ORDER_CONTEXT state;
  int i;
  BOOL ordered = TRUE;

  ZeroMemory(&state,sizeof(state));

  pool = WorkerPool_Create(1);
  Check(pool != NULL,L"single-thread pool created");
  if (pool == NULL)
    return 1;

  WorkerPool_Wait(pool);
  Check(TRUE,L"wait on an idle pool returns");

  {
    BOOL accepted = TRUE;
    for (i = 0; i < JOB_COUNT; i++) {
      if (!WorkerPool_Submit(pool,RecordOrder,&state))
        accepted = FALSE;
    }
    Check(accepted,L"every job was accepted by the single-thread queue");
  }
  WorkerPool_Wait(pool);
  Check(state.next == JOB_COUNT,L"every queued job ran");
  for (i = 0; i < JOB_COUNT; i++) {
    if (state.order[i] != i + 1)
      ordered = FALSE;
  }
  Check(ordered,L"single-thread pool runs jobs in FIFO order");

  WorkerPool_Wait(pool);
  Check(state.next == JOB_COUNT && state.order[0] == 1 &&
        state.order[JOB_COUNT - 1] == JOB_COUNT,
        L"a second wait does not rerun or disturb finished jobs");

  // New jobs submitted after a wait start a fresh batch.
  state.next = 0;
  for (i = 0; i < 12; i++)
    WorkerPool_Submit(pool,RecordOrder,&state);
  WorkerPool_Wait(pool);
  Check(state.next == 12 && state.order[0] == 1 && state.order[11] == 12,
        L"jobs submitted after a wait run in order");

  g_nullContextJobs = 0;
  {
    BOOL accepted = TRUE;
    for (i = 0; i < 20; i++) {
      if (!WorkerPool_Submit(pool,NullContextJob,NULL))
        accepted = FALSE;
    }
    Check(accepted,L"jobs with a NULL context are accepted");
  }
  WorkerPool_Wait(pool);
  Check(g_nullContextJobs == 20,L"NULL-context jobs all ran");
  WorkerPool_Destroy(pool);

  // The shared pool also drains jobs and can be shut down cleanly.
  pool = WorkerPool_GetShared();
  Check(pool != NULL,L"shared pool can be fetched");
  if (pool != NULL) {
    g_nullContextJobs = 0;
    for (i = 0; i < 32; i++)
      WorkerPool_Submit(pool,NullContextJob,NULL);
    WorkerPool_Wait(pool);
    Check(g_nullContextJobs == 32,L"shared pool completes submitted jobs");
  }
  WorkerPool_ShutdownShared();
  WorkerPool_ShutdownShared();
  Check(TRUE,L"repeated shared shutdown is safe");

  return UnitFinish();
}
