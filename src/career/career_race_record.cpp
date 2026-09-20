#include "career/career_race_record.hpp"
#include "platform/mw05/audio_objects.hpp"
#include "platform/mw05/career_race.hpp"
namespace cpa::nfs
{
std::uint32_t CareerRaceRecordView::GetEventKey() const
{
    return game::Field<std::uint32_t>(m_record, game::mw05::CareerRace::RecordKey);
}
bool CareerRaceRecordView::IsEmpty() const
{
    return GetEventKey() == 0;
}
bool CareerRaceRecordView::HasWon() const
{
    return (
           game::Field<std::uint32_t>(m_record, game::mw05::CareerRace::RecordFlags) &
           game::mw05::CareerRace::WonFlag) != 0;
}
} // namespace cpa::nfs
