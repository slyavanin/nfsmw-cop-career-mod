#include "career/career_race_database.hpp"

#include "platform/calling_conventions.hpp"
#include "platform/game_memory.hpp"
#include "platform/mw05/audio_objects.hpp"
#include "platform/mw05/career_race.hpp"
#include "race/race_parameters.hpp"
#include "race/race_status.hpp"

#include <cstring>

namespace cpa::nfs
{
using CareerRace = game::mw05::CareerRace;

CareerRaceDatabaseView CareerRaceDatabaseView::Get()
{
    CareerRaceDatabaseView database;
    auto** slot = reinterpret_cast<void**>(GameMemory::Rebase(CareerRace::Database));
    if (GameMemory::IsReadable(slot))
    {
        database.m_database = *slot;
    }
    return database;
}

bool CareerRaceDatabaseView::ReadRecords(const std::uint8_t*& records, std::uint32_t& count) const
{
    records = nullptr;
    count = 0;
    if (!GameMemory::IsReadable(m_database, CareerRace::DatabaseExtent))
    {
        return false;
    }
    count = game::Field<std::uint32_t>(m_database, CareerRace::RecordCount);
    records = game::Field<const std::uint8_t*>(m_database, CareerRace::Records);
    return count && count <= CareerRace::MaximumRecords &&
           GameMemory::IsReadable(records, count * CareerRace::RecordSize);
}

bool CareerRaceDatabaseView::HasResultRecorder() const
{
    const auto* code = reinterpret_cast<const void*>(GameMemory::Rebase(CareerRace::RecordResult));
    return GameMemory::IsExecutableAddress(code) &&
           GameMemory::IsReadable(code, sizeof(CareerRace::RecordResultSignature)) &&
           std::memcmp(code, CareerRace::RecordResultSignature, sizeof(CareerRace::RecordResultSignature)) == 0;
}

bool CareerRaceDatabaseView::CanRecordRaceResult(std::uint32_t eventKey) const
{
    const std::uint8_t* records = nullptr;
    std::uint32_t count = 0;
    if (!eventKey || !HasResultRecorder() || !ReadRecords(records, count))
    {
        return false;
    }
    for (std::uint32_t i = 0; i < count; ++i)
    {
        const auto key = game::Field<std::uint32_t>(records + i * CareerRace::RecordSize, CareerRace::RecordKey);
        if (!key || key == eventKey)
        {
            return true;
        }
    }
    return false;
}

bool CareerRaceDatabaseView::HasWonRace(std::uint32_t eventKey) const
{
    const std::uint8_t* records = nullptr;
    std::uint32_t count = 0;
    if (!eventKey || !ReadRecords(records, count))
    {
        return false;
    }
    // Native query 5DCA93 creates missing records. Inspect the table directly.
    for (std::uint32_t i = 0; i < count; ++i)
    {
        const auto* record = records + i * CareerRace::RecordSize;
        const auto key = game::Field<std::uint32_t>(record, CareerRace::RecordKey);
        if (key == eventKey)
        {
            return (game::Field<std::uint32_t>(record, CareerRace::RecordFlags) & CareerRace::WonFlag) != 0;
        }
        if (!key)
        {
            break;
        }
    }
    return false;
}

bool CareerRaceDatabaseView::RecordCurrentRaceResult(std::uint32_t expectedEventKey, bool won) const
{
    if (!CanRecordRaceResult(expectedEventKey) ||
        GRaceParametersView(GRaceStatusView::Get().GetParameters()).GetEventKey() != expectedEventKey)
    {
        return false;
    }
    using RecordResult = void(CPA_THISCALL*)(void*, bool);
    reinterpret_cast<RecordResult>(GameMemory::Rebase(CareerRace::RecordResult))(m_database, won);
    return true;
}
} // namespace cpa::nfs
