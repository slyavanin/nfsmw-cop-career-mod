#include "platform/sdk.hpp"
#include "career/career_race_record.hpp"
#include <NFSMODSDK/Game.MW05/AudioObjects.h>
#include <NFSMODSDK/Game.MW05/Abi/CareerRace.h>

namespace cpa::nfs
{
std::uint32_t CareerRaceRecordView::GetEventKey() const
{
    return mw05::GetField<std::uint32_t>(m_record, mw05::abi::CareerRace::RecordKey);
}

bool CareerRaceRecordView::IsEmpty() const
{
    return GetEventKey() == 0;
}

bool CareerRaceRecordView::HasWon() const
{
    return (mw05::GetField<std::uint32_t>(m_record, mw05::abi::CareerRace::RecordFlags) & mw05::abi::CareerRace::WonFlag)
           != 0;
}
} // namespace cpa::nfs
