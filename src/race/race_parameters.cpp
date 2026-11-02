#include "race/race_parameters.hpp"

#include "platform/sdk.hpp"
#include <NFSMODSDK/Game.MW05/Abi/CareerRace.h>
#include <NFSMODSDK/Game.MW05/ExecutableProfile.h>
#include <NFSMODSDK/Game.MW05/MW05.h>

#include <cmath>
#include <cstring>
#include <limits>

namespace cpa::nfs
{
namespace
{
using TGetRaceType = int(NFSMOD_THISCALL*)(native::GRaceParameters*);
using TGetMaximumHeatLevel = float(NFSMOD_THISCALL*)(native::GRaceParameters*);
} // namespace

bool GRaceParametersView::IsValid() const
{
    return GameMemory::IsReadable(m_object);
}

int GRaceParametersView::GetRaceType() const
{
    native::GRaceParameters* pParameters = m_object;
    if (!IsValid())
    {
        return -1;
    }
    const auto getRaceType = reinterpret_cast<TGetRaceType>(GameMemory::Rebase(mw05::address::function::GetRaceType));
    return GameMemory::IsExecutableAddress(reinterpret_cast<void*>(getRaceType)) ? getRaceType(pParameters) : -1;
}

float GRaceParametersView::GetMaximumHeatLevel() const
{
    native::GRaceParameters* pParameters = m_object;
    const auto address = GameMemory::Rebase(mw05::address::function::GetRaceMaximumHeatLevel);
    const auto* code = reinterpret_cast<const std::uint8_t*>(address);
    if (!IsValid() || !GameMemory::IsReadable(code, sizeof(mw05::profile::kExpectedGetRaceMaximumHeatLevelPrologue)) ||
        std::memcmp(
            code,
            mw05::profile::kExpectedGetRaceMaximumHeatLevelPrologue,
            sizeof(mw05::profile::kExpectedGetRaceMaximumHeatLevelPrologue)
        ) != 0)
    {
        return 0.0f;
    }

    const float maximum = reinterpret_cast<TGetMaximumHeatLevel>(address)(pParameters);
    return maximum >= 1.0f ? maximum : 0.0f;
}

std::uint32_t GRaceParametersView::GetCashReward() const
{
    native::GRaceParameters* parameters = m_object;
    const auto address = GameMemory::Rebase(mw05::address::function::GetRaceCashReward);
    const auto* code = reinterpret_cast<const std::uint8_t*>(address);
    if (!GameMemory::IsReadable(parameters, mw05::layout::RaceParametersReadableSize) || !GameMemory::IsReadable(
            code,
            sizeof(mw05::profile::kExpectedGetRaceCashRewardPrologue)
        ) || std::memcmp(
            code,
            mw05::profile::kExpectedGetRaceCashRewardPrologue,
            sizeof(mw05::profile::kExpectedGetRaceCashRewardPrologue)
        ) != 0)
    {
        return 0u;
    }
    using GetReward = float(NFSMOD_THISCALL*)(native::GRaceParameters*);
    const float reward = reinterpret_cast<GetReward>(address)(parameters);
    if (!std::isfinite(reward) || reward <= 0.0f)
    {
        return 0u;
    }
    constexpr auto maximum = std::numeric_limits<std::uint32_t>::max();
    return static_cast<double>(reward) >= maximum ? maximum : static_cast<std::uint32_t>(reward);
}

std::uint32_t GRaceParametersView::GetEventKey() const
{
    using CareerRace = mw05::abi::CareerRace;
    const auto address = GameMemory::Rebase(CareerRace::EventHash);
    const auto* code = reinterpret_cast<const void*>(address);
    if (!GameMemory::IsReadable(m_object, mw05::layout::RaceParametersReadableSize) || !
        GameMemory::IsExecutableAddress(code) || !GameMemory::IsReadable(code, sizeof(CareerRace::EventHashSignature))
        || std::memcmp(code, CareerRace::EventHashSignature, sizeof(CareerRace::EventHashSignature)) != 0)
    {
        return 0u;
    }
    const auto* record = mw05::GetField<const void*>(m_object, CareerRace::ParametersIndex);
    if (record && !GameMemory::IsReadable(record, CareerRace::EventRecordExtent))
    {
        return 0u;
    }
    using GetKey = std::uint32_t(NFSMOD_THISCALL*)(native::GRaceParameters*);
    return reinterpret_cast<GetKey>(address)(m_object);
}

std::uint32_t GRaceParametersView::GetActivityKey() const
{
    using CareerRace = mw05::abi::CareerRace;
    if (!GameMemory::IsReadable(m_object, CareerRace::ParametersIndex + sizeof(void*)))
    {
        return 0u;
    }
    // SetRaceActivity (6031F0 -> 600A20) uses compact record+0 for the
    // activity key. Record+14 is a different key used for career results.
    const auto* record = mw05::GetField<const std::uint32_t*>(m_object, CareerRace::ParametersIndex);
    return GameMemory::IsReadable(record) ? record[0] : 0u;
}
} // namespace cpa::nfs
