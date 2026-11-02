#include "career/career_race_database.hpp"

#include "platform/sdk.hpp"
#include <NFSMODSDK/Game.MW05/AudioObjects.h>
#include <NFSMODSDK/Game.MW05/Abi/CareerRace.h>
#include <NFSMODSDK/Game.MW05/Abi/MilestoneMenu.h>
#include "race/race_parameters.hpp"
#include "race/race_status.hpp"

#include <cstring>

namespace cpa::nfs
{
using CareerRace = mw05::abi::CareerRace;
using Profile = mw05::abi::CareerRace;
using Menu = mw05::abi::MilestoneMenu;

CareerRaceDatabaseView CareerRaceDatabaseView::Get()
{
    CareerRaceDatabaseView database;
    auto** slot = reinterpret_cast<native::CareerRaceDatabase**>(GameMemory::Rebase(CareerRace::Database));
    if (GameMemory::IsReadable(slot))
    {
        database.m_database = *slot;
    }
    return database;
}

GRaceBinView CareerRaceDatabaseView::FindBin(unsigned number) const
{
    if (!GameMemory::IsReadable(m_database, Profile::DatabaseBinsExtent) || !GameMemory::MatchesCode(
            Menu::FindBin,
            Menu::FindBinSignature
        ))
    {
        return GRaceBinView{};
    }
    using FindBin = native::GRaceBin*(NFSMOD_THISCALL*)(native::CareerRaceDatabase*, unsigned);
    return GRaceBinView(GameMemory::GetRebasedFunction<FindBin>(Menu::FindBin)(m_database, number));
}

GRaceBinView CareerRaceDatabaseView::FindBinForEvent(native::GRaceParameters* parameters) const
{
    if (!GameMemory::IsReadable(parameters, Profile::ParametersParent + sizeof(void*)))
    {
        return GRaceBinView{};
    }
    if (!GameMemory::IsReadable(m_database, Profile::DatabaseBinsExtent))
    {
        return GRaceBinView{};
    }
    const auto count = mw05::GetField<std::uint32_t>(m_database, Profile::BinCount);
    auto* bins = mw05::GetField<std::uint8_t*>(m_database, Profile::Bins);
    const auto* parent = mw05::GetField<void*>(parameters, Profile::ParametersParent);
    if (!parent || !count || count > Profile::MaximumBins || !GameMemory::IsReadable(bins, count * Profile::BinSize))
    {
        return GRaceBinView{};
    }
    for (std::uint32_t i = 0; i < count; ++i)
    {
        auto* bin = bins + i * Profile::BinSize;
        if (mw05::GetField<void*>(bin, Profile::BinParent) == parent)
        {
            return GRaceBinView(reinterpret_cast<native::GRaceBin*>(bin));
        }
    }
    return GRaceBinView{};
}

bool CareerRaceDatabaseView::CanRecordRaceResult(std::uint32_t eventKey) const
{
    const native::CareerRaceRecord* records = nullptr;
    std::uint32_t count = 0;
    if (!eventKey || !HasResultRecorder() || !ReadRecords(records, count))
    {
        return false;
    }
    for (std::uint32_t i = 0; i < count; ++i)
    {
        const auto key = RecordAt(records, i).GetEventKey();
        if (!key || key == eventKey)
        {
            return true;
        }
    }
    return false;
}

RaceResultReadStatus CareerRaceDatabaseView::ReadRaceResult(std::uint32_t eventKey, RaceResultSnapshot& result) const
{
    result = {};
    const native::CareerRaceRecord* records = nullptr;
    std::uint32_t count = 0;
    if (!ReadRecords(records, count))
    {
        return RaceResultReadStatus::Unavailable;
    }
    if (!eventKey)
    {
        return RaceResultReadStatus::NotFound;
    }
    // Native query 5DCA93 creates missing records. Inspect the table directly.
    for (std::uint32_t i = 0; i < count; ++i)
    {
        const auto record = RecordAt(records, i);
        const auto key = record.GetEventKey();
        if (key == eventKey)
        {
            result = {key, record.HasWon()};
            return RaceResultReadStatus::Found;
        }
        if (!key)
        {
            break;
        }
    }
    return RaceResultReadStatus::NotFound;
}

bool CareerRaceDatabaseView::EnumerateRaceResults(std::vector<RaceResultSnapshot>& results) const
{
    results.clear();
    const native::CareerRaceRecord* records = nullptr;
    std::uint32_t count = 0;
    if (!ReadRecords(records, count))
    {
        return false;
    }
    for (std::uint32_t i = 0; i < count; ++i)
    {
        const auto record = RecordAt(records, i);
        if (record.IsEmpty())
        {
            break;
        }
        results.push_back({record.GetEventKey(), record.HasWon()});
    }
    return true;
}

bool CareerRaceDatabaseView::HasWonRace(std::uint32_t eventKey) const
{
    RaceResultSnapshot result;
    return ReadRaceResult(eventKey, result) == RaceResultReadStatus::Found && result.won;
}

bool CareerRaceDatabaseView::RecordCurrentRaceResult(std::uint32_t expectedEventKey, bool won) const
{
    if (!CanRecordRaceResult(expectedEventKey) || GRaceParametersView(GRaceStatusView::Get().GetParameters()).
        GetEventKey() != expectedEventKey)
    {
        return false;
    }
    using RecordResult = void(NFSMOD_THISCALL*)(native::CareerRaceDatabase*, bool);
    reinterpret_cast<RecordResult>(GameMemory::Rebase(CareerRace::RecordResult))(m_database, won);
    return true;
}

bool CareerRaceDatabaseView::ReadRecords(const native::CareerRaceRecord*& records, std::uint32_t& count) const
{
    records = nullptr;
    count = 0;
    if (!GameMemory::IsReadable(m_database, CareerRace::DatabaseExtent))
    {
        return false;
    }
    count = mw05::GetField<std::uint32_t>(m_database, CareerRace::RecordCount);
    records = mw05::GetField<const native::CareerRaceRecord*>(m_database, CareerRace::Records);
    return count && count <= CareerRace::MaximumRecords && GameMemory::IsReadable(
               records,
               count * CareerRace::RecordSize
           );
}

CareerRaceRecordView CareerRaceDatabaseView::RecordAt(const native::CareerRaceRecord* records, std::uint32_t index)
{
    return CareerRaceRecordView(
        reinterpret_cast<const native::CareerRaceRecord*>(
            reinterpret_cast<const std::uint8_t*>(records) + index * CareerRace::RecordSize)
    );
}

bool CareerRaceDatabaseView::HasResultRecorder() const
{
    const auto* code = reinterpret_cast<const void*>(GameMemory::Rebase(CareerRace::RecordResult));
    return GameMemory::IsExecutableAddress(code) && GameMemory::IsReadable(
               code,
               sizeof(CareerRace::RecordResultSignature)
           ) && std::memcmp(code, CareerRace::RecordResultSignature, sizeof(CareerRace::RecordResultSignature)) == 0;
}
} // namespace cpa::nfs
