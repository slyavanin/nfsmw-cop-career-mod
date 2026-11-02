#pragma once
#include "platform/sdk.hpp"

#include <cstdint>
#include <vector>
#include "career/career_race_record.hpp"
#include "career/race_bin.hpp"

namespace cpa::nfs
{
enum class RaceResultReadStatus
{
    Found, NotFound, Unavailable
};

struct RaceResultSnapshot final
{
    std::uint32_t eventKey = 0;
    bool won = false;
};

// Descriptive view of the career event database at 0x91E004. Its original
// C++ class name/layout is not established here. Borrow for one synchronous
// operation only; ownership and allocation remain entirely native.
class CareerRaceDatabaseView final
{
public:
    static CareerRaceDatabaseView Get();
    GRaceBinView FindBin(unsigned number) const;
    GRaceBinView FindBinForEvent(native::GRaceParameters* parameters) const;
    bool CanRecordRaceResult(std::uint32_t eventKey) const;
    RaceResultReadStatus ReadRaceResult(std::uint32_t eventKey, RaceResultSnapshot& result) const;
    // Copies the occupied prefix; never calls the native find-or-create query.
    bool EnumerateRaceResults(std::vector<RaceResultSnapshot>& results) const;
    // Read-only query; unlike the native query, does not create missing records.
    bool HasWonRace(std::uint32_t eventKey) const;
    // Native recorder consumes the current GRaceStatus winner. Reject a
    // different event; expectedEventKey does not select the recorded race.
    bool RecordCurrentRaceResult(std::uint32_t expectedEventKey, bool won) const;

private:
    bool ReadRecords(const native::CareerRaceRecord*& records, std::uint32_t& count) const;
    static CareerRaceRecordView RecordAt(const native::CareerRaceRecord* records, std::uint32_t index);
    bool HasResultRecorder() const;
    native::CareerRaceDatabase* m_database = nullptr;
};
} // namespace cpa::nfs
