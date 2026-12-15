// Allocator override checks.
//
// Compiles the same mimalloc static-override translation unit that the
// application uses and verifies that the C allocation entry points are really
// served by mimalloc (and not by the static CRT). This guards the allocator
// integration itself; the application tests exercise it indirectly.

#include <stdio.h>
#include <string.h>
#include <wchar.h>
#include <malloc.h>

#if defined(_MSC_VER)
// The vendored allocator triggers optimizer warnings that are promoted by the
// test harness's /WX. They are produced during code generation, after the
// warning-state push/pop inside NP2Mimalloc.c, so disable the warning here.
#pragma warning(disable : 4702)
#pragma comment(lib, "advapi32.lib")
#endif

#include "../../../mimalloc/NP2Mimalloc.c"

static int g_failures;

static void Check(int condition,const wchar_t *description)
{
  if (condition) {
    wprintf(L"ok   %ls\n",description);
  }
  else {
    wprintf(L"FAIL %ls\n",description);
    g_failures++;
  }
}

int wmain(void)
{
  char *block;
  char *grown;
  char *zeroed;
  void *aligned;
  size_t usable;
  size_t i;

  block = (char *)malloc(64);
  if (block == NULL) {
    wprintf(L"FAIL malloc returned NULL\n");
    return 1;
  }

  Check(mi_check_owned(block) ? 1 : 0,L"malloc is served by mimalloc");

  usable = mi_usable_size(block);
  Check(usable >= 64,L"usable size covers the request");
  Check(_msize(block) == usable,L"_msize agrees with mimalloc");

  memset(block,'x',64);

  grown = (char *)realloc(block,256);
  if (grown == NULL) {
    wprintf(L"FAIL realloc returned NULL\n");
    free(block);
    return 1;
  }
  Check(mi_check_owned(grown) ? 1 : 0,L"realloc stays in mimalloc");
  Check(memcmp(grown,"xxxxxxxx",8) == 0,L"realloc preserves the contents");
  Check(_msize(grown) >= 256,L"realloc grows the usable size");

  zeroed = (char *)calloc(32,4);
  if (zeroed == NULL) {
    wprintf(L"FAIL calloc returned NULL\n");
    free(grown);
    return 1;
  }
  for (i = 0; i < 32 * 4; i++) {
    if (zeroed[i] != 0)
      break;
  }
  Check(i == 32 * 4,L"calloc returns zeroed memory");
  Check(mi_check_owned(zeroed) ? 1 : 0,L"calloc is served by mimalloc");

  aligned = _aligned_malloc(100,64);
  if (aligned == NULL) {
    wprintf(L"FAIL _aligned_malloc returned NULL\n");
    free(zeroed);
    free(grown);
    return 1;
  }
  Check(((uintptr_t)aligned % 64) == 0,L"_aligned_malloc honors the alignment");
  Check(mi_check_owned(aligned) ? 1 : 0,L"_aligned_malloc is served by mimalloc");
  _aligned_free(aligned);

  free(zeroed);
  free(grown);

  if (g_failures != 0) {
    wprintf(L"%d allocator check(s) failed\n",g_failures);
    return 1;
  }

  wprintf(L"all allocator override checks passed\n");
  return 0;
}
