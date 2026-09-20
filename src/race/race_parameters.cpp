#include "race/race_parameters.hpp"

#include "platform/calling_conventions.hpp"
#include "platform/game_memory.hpp"
#include "platform/mw05/career_race.hpp"
#include "platform/mw05/executable_profile.hpp"
#include "platform/mw05/native.hpp"

#include <cmath>
#include <cstring>
#include <limits>

namespace cpa::nfs
{
namespace
{
using TGetRaceType = int(CPA_THISCALL*)(native::GRaceParameters*);
using TGetMaximumHeatLevel = float(CPA_THISCALL*)(native::GRaceParameters*);
} // namespace

bool GRaceParametersView::IsValid() const
{
    return GameMemory::IsReadable(m_object);
}

std::uint32_t GRaceParametersView::GetEventKey() const
{
    using CareerRace = game::mw05::CareerRace;
    const auto address = GameMemory::Rebase(CareerRace::EventHash);
    const auto* code = reinterpret_cast<const void*>(address);
    if (!GameMemory::IsReadable(m_object, game::layout::RaceParametersReadableSize) ||
        !GameMemory::IsExecutableAddress(code) ||
        !GameMemory::IsReadable(code, sizeof(CareerRace::EventHashSignature)) ||
        std::memcmp(code, CareerRace::EventHashSignature, sizeof(CareerRace::EventHashSignature)) != 0)
    {
        return 0u;
    }
    const auto* record = game::Field<const void*>(m_object, CareerRace::ParametersIndex);
    if (record && !GameMemory::IsReadable(record, CareerRace::EventRecordExtent))
    {
        return 0u;
    }
    using GetKey = std::uint32_t(CPA_THISCALL*)(native::GRaceParameters*);
    return reinterpret_cast<GetKey>(address)(m_object);
}

std::uint32_t GRaceParametersView::GetActivityKey() const
{
    using CareerRace = game::mw05::CareerRace;
    if (!GameMemory::IsReadable(m_object, CareerRace::ParametersIndex + sizeof(void*)))
    {
        return 0u;
    }
    // SetRaceActivity (6031F0 -> 600A20) uses compact record+0 for the
    // activity key. Record+14 is a different key used for career results.
    const auto* record = game::Field<const std::uint32_t*>(m_object, CareerRace::ParametersIndex);
    return GameMemory::IsReadable(record) ? record[0] : 0u;
}

int GRaceParametersView::GetRaceType() const
{
    native::GRaceParameters* pParameters = m_object;
    if (!IsValid())
    {
        return -1;
    }
    const auto getRaceType = reinterpret_cast<TGetRaceType>(GameMemory::Rebase(game::address::function::GetRaceType));
    return GameMemory::IsExecutableAddress(reinterpret_cast<void*>(getRaceType)) ? getRaceType(pParameters) : -1;
}

float GRaceParametersView::GetMaximumHeatLevel() const
{
    native::GRaceParameters* pParameters = m_object;
    const auto address = GameMemory::Rebase(game::address::function::GetRaceMaximumHeatLevel);
    const auto* code = reinterpret_cast<const std::uint8_t*>(address);
    if (!IsValid() || !GameMemory::IsReadable(code, sizeof(profile::kExpectedGetRaceMaximumHeatLevelPrologue)) ||
        std::memcmp(
            code,
            profile::kExpectedGetRaceMaximumHeatLevelPrologue,
            sizeof(profile::kExpectedGetRaceMaximumHeatLevelPrologue)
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
    const auto address = GameMemory::Rebase(game::address::function::GetRaceCashReward);
    const auto* code = reinterpret_cast<const std::uint8_t*>(address);
    if (!GameMemory::IsReadable(parameters, game::layout::RaceParametersReadableSize) || !GameMemory::IsReadable(
            code,
            sizeof(profile::kExpectedGetRaceCashRewardPrologue)
        ) || std::memcmp(
            code,
            profile::kExpectedGetRaceCashRewardPrologue,
            sizeof(profile::kExpectedGetRaceCashRewardPrologue)
        ) != 0)
    {
        return 0u;
    }
    using GetReward = float(CPA_THISCALL*)(native::GRaceParameters*);
    const float reward = reinterpret_cast<GetReward>(address)(parameters);
    if (!std::isfinite(reward) || reward <= 0.0f)
    {
        return 0u;
    }
    constexpr auto maximum = std::numeric_limits<std::uint32_t>::max();
    return static_cast<double>(reward) >= maximum ? maximum : static_cast<std::uint32_t>(reward);
}
} // namespace cpa::nfs
