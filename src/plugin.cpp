#include "plugin.hpp"
#include "runtime/police_runtime.hpp"

DWORD WINAPI cpa::InitializePlugin(void*)
{
    return runtime::PoliceRuntime::Instance().Initialize();
}
