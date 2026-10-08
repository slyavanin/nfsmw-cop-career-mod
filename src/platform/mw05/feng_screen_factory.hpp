#pragma once

#include "platform/mw05/types.hpp"
#include "platform/calling_conventions.hpp"
#include <cstddef>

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

static_assert(sizeof(FEngScreenFactoryRecord) == 8u);
static_assert(offsetof(FEngScreenFactoryRecord, szPackageName) == 0u);
static_assert(offsetof(FEngScreenFactoryRecord, pFactory) == 4u);

} // namespace cpa::nfs
