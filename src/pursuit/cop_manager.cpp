#include "pursuit/cop_manager.hpp"
#include "platform/mw05/types.hpp"

#include <cstddef>
#include <cstdint>

#include "platform/game_memory.hpp"
#include "platform/calling_conventions.hpp"
#include "platform/mw05/native.hpp"

namespace cpa::nfs
{
namespace
{
constexpr int MAX_POLICE_VEHICLES = 128;
// NFSMWLimitAdjuster replaces the stock roster allocation and can expose a
// capacity matching its global vehicle pool (2048 in Rework IV). The logical
// pursuit/manager limits remain small, but rejecting that expanded capacity
// made a populated, otherwise valid roster appear as -1 in telemetry.
constexpr int MAX_POLICE_ROSTER_CAPACITY = 4096;
} // namespace

CAICopManager::PoliceVehicleRoster::PoliceVehicleRoster(native::IVehicle** pVehicles, int nCapacity, int nCount) :
    m_pVehicles(pVehicles),
    m_nCapacity(nCapacity),
    m_nCount(nCount)
{
    m_bValid = nCapacity >= 0 && nCapacity <= MAX_POLICE_ROSTER_CAPACITY && nCount >= 0 && nCount <= nCapacity && (
                   nCount == 0 || GameMemory::IsReadable(pVehicles, static_cast<std::size_t>(nCount) * sizeof(void*)));
}

bool CAICopManager::PoliceVehicleRoster::IsValid() const
{
    return m_bValid;
}

native::IVehicle** CAICopManager::PoliceVehicleRoster::GetData() const
{
    return IsValid() ? m_pVehicles : nullptr;
}

int CAICopManager::PoliceVehicleRoster::GetCapacity() const
{
    return IsValid() ? m_nCapacity : -1;
}

int CAICopManager::PoliceVehicleRoster::GetCount() const
{
    return IsValid() ? m_nCount : -1;
}

native::IVehicle* CAICopManager::PoliceVehicleRoster::GetVehicle(int nIndex) const
{
    return IsValid() && nIndex >= 0 && nIndex < m_nCount ? m_pVehicles[nIndex] : nullptr;
}

bool CAICopManager::PoliceVehicleRoster::Contains(native::IVehicle* pVehicle) const
{
    if (!pVehicle || !IsValid())
    {
        return false;
    }
    for (int i = 0; i < m_nCount; ++i)
    {
        if (m_pVehicles[i] == pVehicle)
        {
            return true;
        }
    }
    return false;
}

CAICopManager::CAICopManager(native::AICopManager* pNativeManager) :
    m_pNativeManager(pNativeManager)
{
}

CAICopManager CAICopManager::Get()
{
    auto** ppManager = reinterpret_cast<native::AICopManager**>(GameMemory::Rebase(game::address::global::CopManager));
    return GameMemory::IsReadable(ppManager) ? CAICopManager(*ppManager) : CAICopManager();
}

bool CAICopManager::IsValid() const
{
    return GameMemory::IsReadable(m_pNativeManager, game::layout::CopManagerSpeechActivity + sizeof(void*)) && *
           reinterpret_cast<void**>(m_pNativeManager) == reinterpret_cast<void*>(GameMemory::Rebase(
               game::address::vtable::CopManager
           ));
}

native::AICopManager* CAICopManager::GetNativeObject() const
{
    return IsValid() ? m_pNativeManager : nullptr;
}

bool CAICopManager::AllowsNewPursuits() const
{
    return IsValid() && game::GetField<const std::uint8_t>(
               m_pNativeManager,
               game::layout::CopManagerNoNewPursuitsOrCops
           ) == 0;
}

bool CAICopManager::IsVehicleSpawningEnabled() const
{
    if (!IsValid())
    {
        return false;
    }
    // ICopMgr at primary +0x54, slot 1. The false argument asks about
    // creation rather than despawning; the native method is read-only.
    auto* service = reinterpret_cast<std::uint8_t*>(m_pNativeManager) + game::layout::CopManagerCopInterface;
    using Function = bool(CPA_THISCALL*)(void*, bool);
    const auto function = GameMemory::GetExecutableVirtualFunction<Function>(
        service,
        game::slot::CopManagerVehicleSpawningEnabled
    );
    return function && function(service, false);
}

int CAICopManager::GetActivePoliceCount() const
{
    if (!IsValid())
    {
        return -1;
    }
    const int count = game::GetField<int>(m_pNativeManager, game::layout::CopManagerActivePoliceCount);
    return count >= 0 && count <= MAX_POLICE_VEHICLES ? count : -1;
}

int CAICopManager::GetMaximumPoliceCount() const
{
    if (!IsValid())
    {
        return -1;
    }
    const int count = game::GetField<int>(m_pNativeManager, game::layout::CopManagerMaximumPoliceCount);
    return count >= 0 && count <= MAX_POLICE_VEHICLES ? count : -1;
}

bool CAICopManager::SetMaximumPoliceCount(int nMaximum) const
{
    const int active = GetActivePoliceCount();
    if (active < 0 || nMaximum < active || nMaximum > MAX_POLICE_VEHICLES)
    {
        return false;
    }
    game::GetField<int>(m_pNativeManager, game::layout::CopManagerMaximumPoliceCount) = nMaximum;
    return true;
}

int CAICopManager::GetSupportRequestCount() const
{
    if (!IsValid())
    {
        return -1;
    }
    const int request = game::GetField<int>(m_pNativeManager, game::layout::CopManagerSupportRequestCount);
    return request >= 0 && request <= MAX_POLICE_VEHICLES ? request : -1;
}

native::IPursuit* CAICopManager::GetSupportRequestPursuit() const
{
    return IsValid()
               ? game::GetField<native::IPursuit*>(m_pNativeManager, game::layout::CopManagerSupportRequestPursuit)
               : nullptr;
}

bool CAICopManager::ClearSupportRequestIf(native::IPursuit* pPursuit) const
{
    if (!IsValid() || !pPursuit)
    {
        return false;
    }

    native::IPursuit*& pursuit = game::GetField<native::IPursuit*>(
        m_pNativeManager,
        game::layout::CopManagerSupportRequestPursuit
    );
    if (pursuit != pPursuit)
    {
        return false;
    }

    // Match the manager's native clear order at 0x43EC80..0x43EC86. This is
    // cancellation at a plugin-driven detach boundary, never publication of
    // new work into the queue.
    pursuit = nullptr;
    game::GetField<int>(m_pNativeManager, game::layout::CopManagerSupportRequestCount) = 0;
    return true;
}

native::IVehicle* CAICopManager::GetPursuitRequestVehicle() const
{
    return IsValid()
               ? game::GetField<native::IVehicle*>(m_pNativeManager, game::layout::CopManagerPursuitRequestVehicle)
               : nullptr;
}

bool CAICopManager::SetPursuitRequestVehicle(native::IVehicle* pVehicle) const
{
    if (!IsValid() || !pVehicle)
    {
        return false;
    }
    native::IVehicle*& pRequest = game::GetField<native::IVehicle*>(
        m_pNativeManager,
        game::layout::CopManagerPursuitRequestVehicle
    );
    if (pRequest && pRequest != pVehicle)
    {
        return false;
    }
    pRequest = pVehicle;
    return true;
}

bool CAICopManager::ClearPursuitRequestVehicleIf(native::IVehicle* pVehicle) const
{
    if (!IsValid() || !pVehicle)
    {
        return false;
    }
    native::IVehicle*& pRequest = game::GetField<native::IVehicle*>(
        m_pNativeManager,
        game::layout::CopManagerPursuitRequestVehicle
    );
    if (pRequest != pVehicle)
    {
        return false;
    }
    pRequest = nullptr;
    return true;
}

CAICopManager::PoliceVehicleRoster CAICopManager::GetPoliceVehicleRoster() const
{
    if (!IsValid())
    {
        return {};
    }
    return PoliceVehicleRoster(
        game::GetField<native::IVehicle**>(m_pNativeManager, game::layout::CopManagerPoliceRosterData),
        game::GetField<int>(m_pNativeManager, game::layout::CopManagerPoliceRosterCapacity),
        game::GetField<int>(m_pNativeManager, game::layout::CopManagerPoliceRosterCount)
    );
}

native::IActivity* CAICopManager::GetSpeechActivity() const
{
    return IsValid()
               ? game::GetField<native::IActivity*>(m_pNativeManager, game::layout::CopManagerSpeechActivity)
               : nullptr;
}
} // namespace cpa::nfs
