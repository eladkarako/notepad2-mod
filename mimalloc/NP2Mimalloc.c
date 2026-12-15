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
 * The debug static CRT (/MTd) already defines _expand in libucrtd.lib, so
 * overriding it as well gives LNK2005. mimalloc's own static-override projects
 * avoid this by always using the release CRT. We keep the debug CRT, so only in
 * debug builds we rename that one override out of the way; Notepad2 and its
 * dependencies never call _expand. Every other allocation entry point keeps the
 * mimalloc override.
 */
#if defined(_DEBUG)
#define _expand mi_np2_unused_expand
#endif

#ifndef MI_MALLOC_OVERRIDE
#define MI_MALLOC_OVERRIDE
#endif

#include "src/static.c"

#if defined(_MSC_VER)
#pragma warning(pop)
#endif
