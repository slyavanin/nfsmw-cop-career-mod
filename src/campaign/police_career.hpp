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
    std::uint32_t experienceRequired = 0u;
};

class PoliceCareerProgression final {
public:
    static const std::array<PoliceCareerRankDefinition, 5>& Ranks();
    static const PoliceCareerRankDefinition* RankForBin(
        std::uint8_t currentBin);
    static const PoliceCareerRankDefinition& RankForExperience(std::uint32_t experience);
    static std::uint32_t ExperienceToNextRank(std::uint32_t experience);
    static std::uint32_t ArrestExperience(float heat);
    static std::uint32_t AddExperience(std::uint32_t experience, std::uint32_t reward);
    static std::size_t ClosedCaseCount(
        std::uint8_t currentBin);
};

}  // namespace cpa
