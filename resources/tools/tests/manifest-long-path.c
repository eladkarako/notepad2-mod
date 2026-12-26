// Manifest checks for the built application.
//
// Reads the embedded RT_MANIFEST resource from NP2_TEST_EXE (or from the x64
// build output) and verifies the long-path opt-in, the per-monitor DPI
// awareness declaration, the asInvoker execution level and the Windows 10/11
// compatibility entry. Exits with 77 (skip) when the application has not been
// built yet.

#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <wchar.h>

#define EXIT_SKIP 77

static int g_failures;

static void Check(BOOL condition,const WCHAR *description)
{
  if (condition) {
    wprintf(L"ok   %ls\n",description);
  }
  else {
    wprintf(L"FAIL %ls\n",description);
    g_failures++;
  }
}

static BOOL FindApplicationPath(WCHAR *buffer,size_t count)
{
  DWORD length = GetEnvironmentVariableW(L"NP2_TEST_EXE",buffer,(DWORD)count);
  if (length > 0 && length < count &&
      GetFileAttributesW(buffer) != INVALID_FILE_ATTRIBUTES)
    return TRUE;

  wcscpy_s(buffer,count,L"bin\\x64\\Release\\notepad2_x64.exe");
  if (GetFileAttributesW(buffer) != INVALID_FILE_ATTRIBUTES)
    return TRUE;

  wcscpy_s(buffer,count,L"bin\\x64\\Debug\\notepad2_x64.exe");
  return GetFileAttributesW(buffer) != INVALID_FILE_ATTRIBUTES;
}

// Returns the manifest as UTF-16 text; the caller frees it with free().
static WCHAR *LoadManifestText(const WCHAR *executable)
{
  HMODULE module;
  HRSRC resource;
  HGLOBAL loaded;
  const char *data;
  DWORD size;
  int chars;
  WCHAR *text;

  module = LoadLibraryExW(executable,NULL,
                          LOAD_LIBRARY_AS_DATAFILE | LOAD_LIBRARY_AS_IMAGE_RESOURCE);
  if (module == NULL) {
    wprintf(L"FAIL cannot open the executable (error %lu)\n",GetLastError());
    g_failures++;
    return NULL;
  }

  resource = FindResourceW(module,MAKEINTRESOURCEW(1),RT_MANIFEST);
  if (resource == NULL) {
    wprintf(L"FAIL no RT_MANIFEST resource in %ls\n",executable);
    g_failures++;
    FreeLibrary(module);
    return NULL;
  }

  size = SizeofResource(module,resource);
  loaded = LoadResource(module,resource);
  data = (const char *)LockResource(loaded);
  if (size == 0 || data == NULL) {
    wprintf(L"FAIL empty RT_MANIFEST resource\n");
    g_failures++;
    FreeLibrary(module);
    return NULL;
  }

  chars = MultiByteToWideChar(CP_UTF8,0,data,(int)size,NULL,0);
  if (chars <= 0) {
    wprintf(L"FAIL the manifest is not valid UTF-8\n");
    g_failures++;
    FreeLibrary(module);
    return NULL;
  }

  text = (WCHAR *)malloc(((size_t)chars + 1) * sizeof(WCHAR));
  if (text == NULL) {
    wprintf(L"FAIL out of memory\n");
    g_failures++;
    FreeLibrary(module);
    return NULL;
  }

  if (MultiByteToWideChar(CP_UTF8,0,data,(int)size,text,chars) != chars) {
    wprintf(L"FAIL could not decode the manifest\n");
    g_failures++;
    free(text);
    FreeLibrary(module);
    return NULL;
  }
  text[chars] = L'\0';

  FreeLibrary(module);
  return text;
}

static BOOL Contains(const WCHAR *text,const WCHAR *needle)
{
  return wcsstr(text,needle) != NULL;
}

int wmain(void)
{
  WCHAR application[MAX_PATH];
  WCHAR *manifest;

  if (!FindApplicationPath(application,_countof(application))) {
    wprintf(L"SKIP: application not built (set NP2_TEST_EXE to override)\n");
    return EXIT_SKIP;
  }

  wprintf(L"Reading the embedded manifest of %ls\n",application);
  manifest = LoadManifestText(application);
  if (manifest == NULL)
    return 1;

  Check(Contains(manifest,L"<assemblyIdentity"),L"assembly identity is present");
  Check(Contains(manifest,L"Notepad2-mod"),L"assembly is named Notepad2-mod");

  Check(Contains(manifest,L"level=\"asInvoker\""),
        L"requested execution level is asInvoker");
  Check(!Contains(manifest,L"level=\"requireAdministrator\""),
        L"no requireAdministrator execution level");

  Check(Contains(manifest,L"PerMonitorV2"),
        L"dpiAwareness opts into PerMonitorV2");
  Check(Contains(manifest,L"true/PM"),
        L"legacy dpiAware opt-in is present");

  Check(Contains(manifest,L"<longPathAware") &&
        Contains(manifest,L">true</longPathAware>"),
        L"longPathAware is enabled");

  Check(Contains(manifest,L"8e0f7a12-bfb3-4fe8-b9a5-48fd50a15a9a"),
        L"Windows 10/11 supportedOS entry is present");

  free(manifest);

  if (g_failures != 0) {
    wprintf(L"%d manifest check(s) failed\n",g_failures);
    return 1;
  }

  wprintf(L"all manifest checks passed\n");
  return 0;
}
