/*
 * mimalloc static override for Notepad2-mod.
 *
 * Compiling mimalloc's single-source translation unit directly into the
 * executable (instead of linking an archive) makes its malloc/free
 * definitions take precedence over the static CRT. That is the static
 * override mode documented by mimalloc for Windows builds with /MT.
 *
 * The vendored sources are unchanged; only warning noise from third-party
 * code is suppressed here.
 */

#if defined(_MSC_VER)
#pragma warning(push, 0)
#endif

/*
 * The static override is only enabled for Release configurations. Debug builds
 * keep /MTd and the debug CRT: its _malloc_dbg/_free_dbg bookkeeping must stay
 * paired, and mixing it with mimalloc hangs while the CRT tears down its
 * per-thread data. Refuse an accidental debug-CRT build instead of producing an
 * executable that hangs on exit.
 */
#if defined(_DEBUG)
#error "mimalloc static override requires the release CRT; do not build it in Debug"
#endif

#ifndef MI_MALLOC_OVERRIDE
#define MI_MALLOC_OVERRIDE
#endif

#include "src/static.c"

#if defined(_MSC_VER)
#pragma warning(pop)
#endif
