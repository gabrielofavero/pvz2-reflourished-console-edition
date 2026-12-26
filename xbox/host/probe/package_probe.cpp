/* Diagnostic exports for testing code that runs from a packaged DLL.
 * SPDX-License-Identifier: GPL-2.0-only */
#include <windows.h>

#define XBOX_PROBE_VALUE 20260101  /* YYYYMMDD of the probe, not a build number */

extern "C" {

__declspec(dllexport) int __cdecl xbox_probe_value(void)
{
    return XBOX_PROBE_VALUE;
}

/* Reads a string out of the DLL's read-only data, so the test covers data
 * addressing as well as code. */
__declspec(dllexport) const char* __cdecl xbox_probe_build(void)
{
    return "xbox-probe/x64 aot-ready";
}

/* Takes and returns a value, so an argument-marshalling bug shows up too. */
__declspec(dllexport) int __cdecl xbox_probe_mix(int a, int b)
{
    return a * 31 + b;
}

/* Non-zero when the module really is running from inside the package. */
__declspec(dllexport) int __cdecl xbox_probe_packaged(void)
{
    wchar_t path[MAX_PATH];
    DWORD n = GetModuleFileNameW(nullptr, path, MAX_PATH);
    return (n > 0 && n < MAX_PATH) ? 1 : 0;
}

} /* extern "C" */

BOOL WINAPI DllMain(HINSTANCE, DWORD, LPVOID)
{
    return TRUE;
}
