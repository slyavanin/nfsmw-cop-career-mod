#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace cpa {

enum class PoliceCareerRank : std::uint8_t {
    PatrolOfficer,
    SeniorPatrolOfficer,
    PursuitSpecialist,
    FederalTaskForce,
    SergeantMajorCrimes,
};

struct PoliceCareerRankDefinition final {
    PoliceCareerRank rank = PoliceCareerRank::PatrolOfficer;
    const char* localizationKey = nullptr;
    std::uint8_t entryBin = 16;
    std::uint8_t finalBin = 13;
};

class PoliceCareerProgression final {
public:
    static const std::array<PoliceCareerRankDefinition, 5>& Ranks();
    static const PoliceCareerRankDefinition* RankForBin(
        std::uint8_t currentBin);
    static std::size_t ClosedCaseCount(
        std::uint8_t currentBin);
};

}  // namespace cpa
