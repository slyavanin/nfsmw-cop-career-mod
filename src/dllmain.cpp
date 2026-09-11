#include <windows.h>

#include "plugin.hpp"

BOOL WINAPI DllMain(HINSTANCE instance, DWORD reason, void*)
{
    if (reason != DLL_PROCESS_ATTACH)
    {
        return TRUE;
    }

    DisableThreadLibraryCalls(instance);
    HANDLE thread = CreateThread(nullptr, 0, &cpa::InitializePlugin, nullptr, 0, nullptr);
    if (thread)
    {
        CloseHandle(thread);
    }
    return TRUE;
}
