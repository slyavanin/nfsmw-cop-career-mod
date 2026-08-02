#include "campaign/police_career.hpp"

namespace cpa {
namespace {

constexpr std::array<PoliceCareerRankDefinition, 5> kRanks{{
    {
        PoliceCareerRank::PatrolOfficer,
        "POLICE_RANK_PATROL_OFFICER",
        16,
        13,
    },
    {
        PoliceCareerRank::SeniorPatrolOfficer,
        "POLICE_RANK_SENIOR_PATROL",
        12,
        9,
    },
    {
        PoliceCareerRank::PursuitSpecialist,
        "POLICE_RANK_PURSUIT_SPECIALIST",
        8,
        5,
    },
    {
        PoliceCareerRank::FederalTaskForce,
        "POLICE_RANK_FEDERAL_TASK_FORCE",
        4,
        2,
    },
    {
        PoliceCareerRank::SergeantMajorCrimes,
        "POLICE_RANK_SERGEANT_MAJOR_CRIMES",
        1,
        1,
    },
}};

}  // namespace

const std::array<PoliceCareerRankDefinition, 5>&
PoliceCareerProgression::Ranks() {
    return kRanks;
}

const PoliceCareerRankDefinition*
PoliceCareerProgression::RankForBin(
    std::uint8_t currentBin) {
    if (currentBin < 1 || currentBin > 16) {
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

std::size_t PoliceCareerProgression::ClosedCaseCount(
    std::uint8_t currentBin) {
    return currentBin >= 1 && currentBin <= 16
        ? static_cast<std::size_t>(16u - currentBin)
        : 0u;
}

}  // namespace cpa
