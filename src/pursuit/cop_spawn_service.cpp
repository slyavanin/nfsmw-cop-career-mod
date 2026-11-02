#include "pursuit/cop_spawn_service.hpp"

#include <cstring>
#include "platform/sdk.hpp"
#include <NFSMODSDK/Game.MW05/MW05.h>
#include <NFSMODSDK/Game.MW05/ExecutableProfile.h>

namespace cpa::nfs
{
bool CopSpawnService::Enqueue(
    const Vector3& position,
    const Vector3& heading,
    const char* vehicleName,
    bool inPursuit,
    bool roadblock
) const
{
    using namespace mw05::profile;
    using CopSpawnServiceResetFn = void(NFSMOD_THISCALL*)(void*, bool);
    using CopSpawnServiceEnqueueFn = void(NFSMOD_THISCALL*)(
        void*,
        const Vector3*,
        const Vector3*,
        const char*,
        bool,
        bool
    );
    if (!vehicleName || !vehicleName[0])
    {
        return false;
    }
    auto** serviceSlot = reinterpret_cast<void**>(GameMemory::Rebase(mw05::address::global::CopSpawnService));
    if (!GameMemory::IsReadable(serviceSlot) || !GameMemory::IsReadable(*serviceSlot))
    {
        return false;
    }
    void* service = *serviceSlot;
    auto** table = *reinterpret_cast<void***>(service);
    if (table != reinterpret_cast<void**>(GameMemory::Rebase(mw05::address::vtable::CopSpawnService)) || !
        GameMemory::IsReadable(table + mw05::slot::CopSpawnServiceReset, sizeof(void*)))
    {
        return false;
    }

    const auto reset = reinterpret_cast<CopSpawnServiceResetFn>(table[mw05::slot::CopSpawnServiceReset]);
    const auto enqueue = reinterpret_cast<CopSpawnServiceEnqueueFn>(table[mw05::slot::CopSpawnServiceEnqueue]);
    if (reinterpret_cast<std::uintptr_t>(reset) != GameMemory::Rebase(mw05::address::function::CopSpawnServiceReset) ||
        reinterpret_cast<std::uintptr_t>(enqueue) != GameMemory::Rebase(mw05::address::function::CopSpawnServiceEnqueue)
        || !GameMemory::IsReadable(reinterpret_cast<const void*>(reset), sizeof(kExpectedCopSpawnServiceResetPrologue))
        || std::memcmp(
            reinterpret_cast<const void*>(reset),
            kExpectedCopSpawnServiceResetPrologue,
            sizeof(kExpectedCopSpawnServiceResetPrologue)
        ) != 0 || !GameMemory::IsReadable(
            reinterpret_cast<const void*>(enqueue),
            sizeof(kExpectedCopSpawnServiceEnqueuePrologue)
        ) || std::memcmp(
            reinterpret_cast<const void*>(enqueue),
            kExpectedCopSpawnServiceEnqueuePrologue,
            sizeof(kExpectedCopSpawnServiceEnqueuePrologue)
        ) != 0)
    {
        return false;
    }

    reset(service, false);
    enqueue(service, &position, &heading, vehicleName, inPursuit, roadblock);
    return true;
}
} // namespace cpa::nfs
