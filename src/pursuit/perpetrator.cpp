#include "pursuit/perpetrator.hpp"

#include <cmath>
#include <cstdint>

#include "platform/calling_conventions.hpp"
#include "platform/game_memory.hpp"
#include "platform/mw05/native.hpp"
#include "vehicle/vehicle.hpp"

namespace cpa::nfs
{
namespace
{
constexpr float kHeatUpdateTolerance = 0.01f;

using TGetHeat = float(CPA_THISCALL*)(native::IPerpetrator*);
using TSetHeat = void(CPA_THISCALL*)(native::IPerpetrator*, float);
template <typename Profile>
using TGetProfile = Profile*(CPA_THISCALL*)(native::IPerpetrator*);
} // namespace

IPerpetratorView::IPerpetratorView() = default;

IPerpetratorView::IPerpetratorView(NativeType* pNativePerpetrator) :
    m_pNativePerpetrator(pNativePerpetrator)
{
}

IPerpetratorView IPerpetratorView::Find(const IVehicleView& vehicle)
{
    return IPerpetratorView(vehicle.GetPerpetrator());
}

bool IPerpetratorView::IsValid() const
{
    return GameMemory::IsReadable(m_pNativePerpetrator) && GameMemory::GetExecutableVirtualFunction<TGetHeat>(
               m_pNativePerpetrator,
               game::slot::PerpetratorGetHeat
           ) && GameMemory::GetExecutableVirtualFunction<TSetHeat>(m_pNativePerpetrator, game::slot::PerpetratorSetHeat);
}

IPerpetratorView::NativeType* IPerpetratorView::GetNativeObject() const
{
    return IsValid() ? m_pNativePerpetrator : nullptr;
}

float IPerpetratorView::GetHeat() const
{
    const auto getHeat = GameMemory::GetExecutableVirtualFunction<TGetHeat>(
        m_pNativePerpetrator,
        game::slot::PerpetratorGetHeat
    );
    if (!getHeat)
    {
        return 0.0f;
    }
    const float heat = getHeat(m_pNativePerpetrator);
    return std::isfinite(heat) ? heat : 0.0f;
}

bool IPerpetratorView::SetHeat(float fHeat) const
{
    if (!std::isfinite(fHeat) || fHeat < 1.0f)
    {
        return false;
    }
    const auto setHeat = GameMemory::GetExecutableVirtualFunction<TSetHeat>(
        m_pNativePerpetrator,
        game::slot::PerpetratorSetHeat
    );
    if (!setHeat)
    {
        return false;
    }

    setHeat(m_pNativePerpetrator, fHeat);
    const float applied = GetHeat();
    return std::isfinite(applied) && std::fabs(applied - fHeat) < kHeatUpdateTolerance && HasPursuitProfiles();
}

native::Attrib::Gen::pursuitescalation* IPerpetratorView::GetEscalationProfile() const
{
    const auto getProfile = GameMemory::GetExecutableVirtualFunction<TGetProfile<native::Attrib::Gen::pursuitescalation>>(
        m_pNativePerpetrator,
        game::slot::PerpetratorEscalationProfile
    );
    return getProfile ? getProfile(m_pNativePerpetrator) : nullptr;
}

native::Attrib::Gen::pursuitlevels* IPerpetratorView::GetLevelProfile() const
{
    const auto getProfile = GameMemory::GetExecutableVirtualFunction<TGetProfile<native::Attrib::Gen::pursuitlevels>>(
        m_pNativePerpetrator,
        game::slot::PerpetratorLevelProfile
    );
    return getProfile ? getProfile(m_pNativePerpetrator) : nullptr;
}

native::Attrib::Gen::pursuitsupport* IPerpetratorView::GetSupportProfile() const
{
    const auto getProfile = GameMemory::GetExecutableVirtualFunction<TGetProfile<native::Attrib::Gen::pursuitsupport>>(
        m_pNativePerpetrator,
        game::slot::PerpetratorSupportProfile
    );
    return getProfile ? getProfile(m_pNativePerpetrator) : nullptr;
}

bool IPerpetratorView::HasPursuitProfiles() const
{
    return GetEscalationProfile() && GetLevelProfile() && GetSupportProfile();
}
} // namespace cpa::nfs
