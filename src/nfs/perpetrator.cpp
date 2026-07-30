#include "nfs/perpetrator.hpp"

#include <cmath>
#include <cstdint>

#include "core/calling_conventions.hpp"
#include "core/game_memory.hpp"
#include "nfs/game_memory.hpp"
#include "nfs/vehicle.hpp"

namespace cpa::nfs
{
namespace
{

using TGetHeat = float(CPA_THISCALL*)(void*);
using TSetHeat = void(CPA_THISCALL*)(void*, float);
using TGetProfile = void*(CPA_THISCALL*)(void*);

template <typename TFunction>
TFunction ResolveVirtual(void* pObject, std::size_t nSlot)
{
    const auto function =
        GameMemory::VirtualFunction<TFunction>(
            pObject, nSlot);
    return function &&
        GameMemory::IsExecutableAddress(
            reinterpret_cast<const void*>(function))
        ? function
        : nullptr;
}

} // namespace

CPerpetrator::CPerpetrator() = default;

CPerpetrator::CPerpetrator(
    void* pNativePerpetrator)
    : m_pNativePerpetrator(pNativePerpetrator)
{
}

CPerpetrator CPerpetrator::Find(
    const CIVehicle& vehicle)
{
    return CPerpetrator(
        vehicle.FindInterface(
            game::address::function::
                GetPerpetratorInterfaceHandle));
}

bool CPerpetrator::IsValid() const
{
    return GameMemory::IsReadable(
               m_pNativePerpetrator) &&
        ResolveVirtual<TGetHeat>(
            m_pNativePerpetrator,
            game::slot::PerpetratorGetHeat) &&
        ResolveVirtual<TSetHeat>(
            m_pNativePerpetrator,
            game::slot::PerpetratorSetHeat);
}

void* CPerpetrator::GetNativeObject() const
{
    return IsValid()
        ? m_pNativePerpetrator
        : nullptr;
}

float CPerpetrator::GetHeat() const
{
    const auto getHeat =
        ResolveVirtual<TGetHeat>(
            m_pNativePerpetrator,
            game::slot::PerpetratorGetHeat);
    if (!getHeat)
    {
        return 0.0f;
    }
    const float heat =
        getHeat(m_pNativePerpetrator);
    return std::isfinite(heat)
        ? heat
        : 0.0f;
}

bool CPerpetrator::SetHeat(float fHeat) const
{
    if (!std::isfinite(fHeat) ||
        fHeat < 1.0f)
    {
        return false;
    }
    const auto setHeat =
        ResolveVirtual<TSetHeat>(
            m_pNativePerpetrator,
            game::slot::PerpetratorSetHeat);
    if (!setHeat)
    {
        return false;
    }

    setHeat(m_pNativePerpetrator, fHeat);
    const float applied = GetHeat();
    return std::isfinite(applied) &&
        std::fabs(applied - fHeat) < 0.01f &&
        HasPursuitProfiles();
}

void* CPerpetrator::GetEscalationProfile() const
{
    const auto getProfile =
        ResolveVirtual<TGetProfile>(
            m_pNativePerpetrator,
            game::slot::
                PerpetratorEscalationProfile);
    return getProfile
        ? getProfile(m_pNativePerpetrator)
        : nullptr;
}

void* CPerpetrator::GetLevelProfile() const
{
    const auto getProfile =
        ResolveVirtual<TGetProfile>(
            m_pNativePerpetrator,
            game::slot::PerpetratorLevelProfile);
    return getProfile
        ? getProfile(m_pNativePerpetrator)
        : nullptr;
}

void* CPerpetrator::GetSupportProfile() const
{
    const auto getProfile =
        ResolveVirtual<TGetProfile>(
            m_pNativePerpetrator,
            game::slot::PerpetratorSupportProfile);
    return getProfile
        ? getProfile(m_pNativePerpetrator)
        : nullptr;
}

bool CPerpetrator::HasPursuitProfiles() const
{
    return GetEscalationProfile() &&
        GetLevelProfile() &&
        GetSupportProfile();
}

} // namespace cpa::nfs
