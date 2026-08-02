#include "nfs/cop_manager.hpp"

#include <cstddef>
#include <cstdint>

#include "core/game_memory.hpp"
#include "nfs/game_memory.hpp"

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

}

CPoliceVehicleRoster::CPoliceVehicleRoster(
    void** pVehicles, int nCapacity, int nCount)
    : m_pVehicles(pVehicles)
    , m_nCapacity(nCapacity)
    , m_nCount(nCount)
{
    m_bValid =
        nCapacity >= 0 &&
        nCapacity <= MAX_POLICE_ROSTER_CAPACITY &&
        nCount >= 0 &&
        nCount <= nCapacity &&
        (nCount == 0 ||
         GameMemory::IsReadable(
             pVehicles,
             static_cast<std::size_t>(nCount) *
                 sizeof(void*)));
}

bool CPoliceVehicleRoster::IsValid() const
{
    return m_bValid;
}

void** CPoliceVehicleRoster::GetData() const
{
    return IsValid() ? m_pVehicles : nullptr;
}

int CPoliceVehicleRoster::GetCapacity() const
{
    return IsValid() ? m_nCapacity : -1;
}

int CPoliceVehicleRoster::GetCount() const
{
    return IsValid() ? m_nCount : -1;
}

void* CPoliceVehicleRoster::GetVehicle(
    int nIndex) const
{
    return IsValid() &&
           nIndex >= 0 &&
           nIndex < m_nCount
        ? m_pVehicles[nIndex]
        : nullptr;
}

bool CPoliceVehicleRoster::Contains(
    void* pVehicle) const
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

CAICopManager::CAICopManager(void* pNativeManager)
    : m_pNativeManager(pNativeManager)
{
}

CAICopManager CAICopManager::Get()
{
    auto** ppManager = reinterpret_cast<void**>(
        GameMemory::Rebase(
            game::address::global::CopManager));
    return GameMemory::IsReadable(ppManager)
        ? CAICopManager(*ppManager)
        : CAICopManager();
}

bool CAICopManager::IsValid() const
{
    return GameMemory::IsReadable(
               m_pNativeManager,
               game::layout::CopManagerSpeechActivity +
                   sizeof(void*)) &&
        *reinterpret_cast<void**>(m_pNativeManager) ==
            reinterpret_cast<void*>(
                GameMemory::Rebase(
                    game::address::vtable::CopManager));
}

void* CAICopManager::GetNativeObject() const
{
    return IsValid() ? m_pNativeManager : nullptr;
}

bool CAICopManager::AllowsNewPursuits() const
{
    return IsValid() &&
        game::Field<const std::uint8_t>(
            m_pNativeManager,
            game::layout::
                CopManagerNoNewPursuitsOrCops) == 0;
}

int CAICopManager::GetActivePoliceCount() const
{
    if (!IsValid())
    {
        return -1;
    }
    const int count = game::Field<int>(
        m_pNativeManager,
        game::layout::CopManagerActivePoliceCount);
    return count >= 0 && count <= MAX_POLICE_VEHICLES
        ? count
        : -1;
}

int CAICopManager::GetMaximumPoliceCount() const
{
    if (!IsValid())
    {
        return -1;
    }
    const int count = game::Field<int>(
        m_pNativeManager,
        game::layout::CopManagerMaximumPoliceCount);
    return count >= 0 && count <= MAX_POLICE_VEHICLES
        ? count
        : -1;
}

bool CAICopManager::SetMaximumPoliceCount(
    int nMaximum) const
{
    const int active = GetActivePoliceCount();
    if (active < 0 ||
        nMaximum < active ||
        nMaximum > MAX_POLICE_VEHICLES)
    {
        return false;
    }
    game::Field<int>(
        m_pNativeManager,
        game::layout::CopManagerMaximumPoliceCount) =
            nMaximum;
    return true;
}

int CAICopManager::GetSupportRequestCount() const
{
    if (!IsValid())
    {
        return -1;
    }
    const int request = game::Field<int>(
        m_pNativeManager,
        game::layout::CopManagerSupportRequestCount);
    return request >= 0 && request <= MAX_POLICE_VEHICLES
        ? request
        : -1;
}

void* CAICopManager::GetSupportRequestPursuit() const
{
    return IsValid()
        ? game::Field<void*>(
              m_pNativeManager,
              game::layout::CopManagerSupportRequestPursuit)
        : nullptr;
}

bool CAICopManager::ClearSupportRequestIf(
    void* pPursuit) const
{
    if (!IsValid() || !pPursuit)
    {
        return false;
    }

    void*& pursuit = game::Field<void*>(
        m_pNativeManager,
        game::layout::CopManagerSupportRequestPursuit);
    if (pursuit != pPursuit)
    {
        return false;
    }

    // Match the manager's native clear order at 0x43EC80..0x43EC86. This is
    // cancellation at a plugin-driven detach boundary, never publication of
    // new work into the queue.
    pursuit = nullptr;
    game::Field<int>(
        m_pNativeManager,
        game::layout::CopManagerSupportRequestCount) = 0;
    return true;
}

void* CAICopManager::GetPursuitRequestVehicle() const
{
    return IsValid()
        ? game::Field<void*>(
              m_pNativeManager,
              game::layout::
                  CopManagerPursuitRequestVehicle)
        : nullptr;
}

bool CAICopManager::SetPursuitRequestVehicle(
    void* pVehicle) const
{
    if (!IsValid() || !pVehicle)
    {
        return false;
    }
    void*& pRequest = game::Field<void*>(
        m_pNativeManager,
        game::layout::CopManagerPursuitRequestVehicle);
    if (pRequest && pRequest != pVehicle)
    {
        return false;
    }
    pRequest = pVehicle;
    return true;
}

bool CAICopManager::ClearPursuitRequestVehicleIf(
    void* pVehicle) const
{
    if (!IsValid() || !pVehicle)
    {
        return false;
    }
    void*& pRequest = game::Field<void*>(
        m_pNativeManager,
        game::layout::CopManagerPursuitRequestVehicle);
    if (pRequest != pVehicle)
    {
        return false;
    }
    pRequest = nullptr;
    return true;
}

CPoliceVehicleRoster
CAICopManager::GetPoliceVehicleRoster() const
{
    if (!IsValid())
    {
        return {};
    }
    return CPoliceVehicleRoster(
        game::Field<void**>(
            m_pNativeManager,
            game::layout::CopManagerPoliceRosterData),
        game::Field<int>(
            m_pNativeManager,
            game::layout::CopManagerPoliceRosterCapacity),
        game::Field<int>(
            m_pNativeManager,
            game::layout::CopManagerPoliceRosterCount));
}

void* CAICopManager::GetSpeechActivity() const
{
    return IsValid()
        ? game::Field<void*>(
              m_pNativeManager,
              game::layout::CopManagerSpeechActivity)
        : nullptr;
}

} // namespace cpa::nfs
