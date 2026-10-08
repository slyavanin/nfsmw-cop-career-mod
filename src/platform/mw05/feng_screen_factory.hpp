#pragma once

#include "platform/mw05/types.hpp"
#include "platform/calling_conventions.hpp"

namespace cpa::nfs
{
// Only the established three pointer fields; pointee ownership remains native.
struct FEngScreenConstructorData final
{
    const char* packageName;
    native::FrontendOwner* frontendOwner;
    native::FrontendScreenContext* context;
};

using FEngScreenFactory = native::FrontendScreen*(CPA_CDECL*)(FEngScreenConstructorData*);

struct FEngScreenFactoryRecord final
{
    const char* szPackageName = nullptr;
    FEngScreenFactory pFactory = nullptr;
};

} // namespace cpa::nfs
