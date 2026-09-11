#pragma once

#include "campaign/police_campaign.hpp"

#include <array>
#include <cstddef>
#include <cstdint>

namespace cpa {

inline constexpr std::uint8_t kPatrolOfficerFinalBin = 13;

inline constexpr std::size_t kPoliceCareerRankCount = 5;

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
    std::uint8_t entryBin = PoliceCampaignFirstBin;
    std::uint8_t finalBin = kPatrolOfficerFinalBin;
    std::uint32_t experienceRequired = 0u;
};

class PoliceCareerProgression final {
public:
    static const std::array<PoliceCareerRankDefinition, kPoliceCareerRankCount>& Ranks();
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
