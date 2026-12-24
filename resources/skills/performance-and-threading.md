# Performance and threading

The long-term direction is to move work off the main (UI) thread and use modern
multi-threading where it is safe. This is a gradual migration; correctness and
the look and feel come first.

## Principles

* The window procedure and message handlers must stay responsive. Never block
  the UI thread on I/O, hashing, large scans, or waiting for another thread.
* Prefer message-passing to shared mutable state. Post results back to the UI
  thread with `PostMessage`/`SendMessage` and a well-defined message.
* Do not touch HWNDs, GDI objects, or Scintilla from a worker thread unless the
  engine explicitly supports it.
* Keep the number of threads bounded; do not create a thread per keystroke.
* Avoid premature threading. Measure first.

## Patterns

* **Background jobs**: submit work to the shared pool in `src/Worker.c`; a job
  must not touch windows, GDI objects or Scintilla. Post the result to the UI
  thread and apply it there. Queued jobs are discarded at shutdown, so the
  caller keeps ownership of the job context.
* **File load/save**: parse/convert on a worker, hand the buffer to the UI
  thread for insertion. Use a dedicated struct for the transfer and free it in
  the UI thread. `EditReadFile()` / `EditApplyFile()` are the concrete split:
  the read detects and converts off-thread, the apply sets the codepage and the
  document on the UI thread. `EditSavePrepare()` / `EditSaveWrite()` split a
  save the other way: the prepare applies the line-ending and trailing-blank
  fix-ups, opens the target and snapshots the text on the UI thread, the write
  converts and writes the snapshot without touching a window. Keep one job per
  document: a new open cancels and joins the previous one with
  `WorkerPool_Wait()` before its context is freed, and posted results carry an
  id so a late message cannot apply to a newer job. A save cannot be cancelled
  once the write started, so callers that need the result join it first.
  Reload and revert stay synchronous because their callers restore the caret,
  selection and scroll position or act on the loaded text immediately; their
  read and conversion still use the parallel helpers below.
* **Data-parallel loops**: `WorkerParallel_For(taskCount, task, context)` in
  `src/Worker.c` runs a bounded team of helpers plus the caller (at most
  `WORKER_PARALLEL_MAX_THREADS`, 8 threads). One job runs at a time behind a
  gate and task indices are reserved under the job lock; tasks must write to
  disjoint ranges and the context must stay alive until the call returns.
  `WorkerParallel_Shutdown()` joins the team before the CRT shuts down. Use it
  for CPU-heavy chunk conversions (multipart file I/O and `PIO_ConvertText`);
  keep stateful code pages and unsupported conversions on a serial fallback.
* **Mapped file I/O**: `src/ParallelIO.c` maps input read-only with a heap
  `ReadFile` fallback and splits it on UTF-8 code points, UTF-16 code units
  (including surrogate pairs) or DBCS lead bytes so chunks convert
  independently. The writer measures the exact output size first, preallocates
  and truncates with `SetFilePointerEx`/`SetEndOfFile`, maps it
  `PAGE_READWRITE`, writes disjoint ranges in parallel, flushes and unmaps; a
  write-only target falls back to serial positioned `WriteFile`. Lossy 8-bit
  saves are preflighted before the file is touched and only written with
  `WC_NO_BEST_FIT_CHARS` when the caller permits data loss. Capture worker
  failures in an atomic first-error field and report them through
  `Err_Capture` on the calling thread, because the error chain is
  thread-local.
* **Editable document during a background save**: because the document stays
  editable, record a change counter (`SCN_MODIFIED` with `SC_MOD_INSERTTEXT` /
  `SC_MOD_DELETETEXT`) at the snapshot and only move the save point and clear
  the modified marker when it is unchanged at completion; otherwise the text
  changed while it was written and must stay marked unsaved.
* **Large Base64 edits**: selections of 64 KiB or more are snapshotted on the
  UI thread and encoded/decoded on the shared worker pool. The posted result is
  applied only when the document change counter and selection/caret/anchor are
  unchanged; a second Base64 command is ignored while a job is active, and the
  job is joined at window destruction or session end. Smaller selections stay
  synchronous on the UI thread.
* **Large searches / replace-all**: run the scan on a worker, post progress,
  and apply edits in batches on the UI thread.
* **Syntax / word counts**: compute off-thread, publish immutable results.
* **Cancellation**: use an atomic flag (e.g. `Interlocked*`) checked in loops;
  never `TerminateThread`.

## Synchronization

* Use `CRITICAL_SECTION` for short, non-blocking critical sections; never call
  into the UI or block on I/O while holding one.
* Use `SRWLOCK` for read-mostly shared data.
* Use `CONDITION_VARIABLE` instead of sleeping/polling.
* Use thread-safe queues for producer/consumer hand-off.
* Every lock needs a documented owner and scope. Prefer lock-free immutable
  snapshots over fine-grained locking.

## Scintilla

* Scintilla is largely single-threaded for editing. Do document preparation off
  thread, then call into Scintilla on the UI thread.
* Batch `SCI_*` calls; avoid one call per character.

## Measuring

* `bin\build-x64.cmd` produces an optimized binary; profile Release, not Debug.
* Prefer wall-clock timing around real operations and keep instrumentation out
  of shipped code or behind a debug macro.

## Rules

* No busy-wait loops; no `Sleep()` as synchronization.
* No detached threads that outlive application shutdown without a join point.
* No data races. If unsure, protect it and add a comment explaining the
  ownership.
