#include "campaign/police_career.hpp"
#include "campaign/police_campaign.hpp"

#include <cmath>
#include <limits>

namespace cpa {

namespace {
constexpr double kArrestExperiencePerHeatLevel = 1000.0;

constexpr std::array<PoliceCareerRankDefinition, kPoliceCareerRankCount> kRanks{{
    {
        PoliceCareerRank::PatrolOfficer,
        "POLICE_RANK_PATROL_OFFICER",
        16,
        13,
        0u,
    },
    {
        PoliceCareerRank::SeniorPatrolOfficer,
        "POLICE_RANK_SENIOR_PATROL",
        12,
        9,
        25000u,
    },
    {
        PoliceCareerRank::PursuitSpecialist,
        "POLICE_RANK_PURSUIT_SPECIALIST",
        8,
        5,
        100000u,
    },
    {
        PoliceCareerRank::FederalTaskForce,
        "POLICE_RANK_FEDERAL_TASK_FORCE",
        4,
        2,
        250000u,
    },
    {
        PoliceCareerRank::SergeantMajorCrimes,
        "POLICE_RANK_SERGEANT_MAJOR_CRIMES",
        1,
        1,
        500000u,
    },
}};

}  // namespace

const std::array<PoliceCareerRankDefinition, kPoliceCareerRankCount>&
PoliceCareerProgression::Ranks() {
    return kRanks;
}

const PoliceCareerRankDefinition*
PoliceCareerProgression::RankForBin(
    std::uint8_t currentBin) {
    if (currentBin < 1 || currentBin > PoliceCampaignFirstBin) {
        return nullptr;
    }
    for (const auto& rank : Ranks()) {
        if (currentBin <= rank.entryBin &&
            currentBin >= rank.finalBin) {
            return &rank;
        }
    }
    return nullptr;
}

const PoliceCareerRankDefinition& PoliceCareerProgression::RankForExperience(
    std::uint32_t experience) {
    for (auto it = kRanks.rbegin(); it != kRanks.rend(); ++it)
        if (experience >= it->experienceRequired) return *it;
    return kRanks.front();
}

std::uint32_t PoliceCareerProgression::ExperienceToNextRank(std::uint32_t experience) {
    for (const auto& rank : kRanks)
        if (experience < rank.experienceRequired) return rank.experienceRequired - experience;
    return 0u;
}

std::uint32_t PoliceCareerProgression::ArrestExperience(float heat) {
    if (!std::isfinite(heat) || heat < 1.0f) return 0u;
    // Heat rises fractionally between pursuit levels. Only a reached level counts.
    const double reward = std::floor(static_cast<double>(heat)) * kArrestExperiencePerHeatLevel;
    const auto maximum = std::numeric_limits<std::uint32_t>::max();
    return reward >= maximum ? maximum : static_cast<std::uint32_t>(reward);
}

std::uint32_t PoliceCareerProgression::AddExperience(
    std::uint32_t experience, std::uint32_t reward) {
    const auto maximum = std::numeric_limits<std::uint32_t>::max();
    return reward > maximum - experience ? maximum : experience + reward;
}

std::size_t PoliceCareerProgression::ClosedCaseCount(
    std::uint8_t currentBin) {
    return currentBin >= 1 && currentBin <= PoliceCampaignFirstBin
        ? static_cast<std::size_t>(PoliceCampaignFirstBin - currentBin)
        : 0u;
}

}  // namespace cpa
