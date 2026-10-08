#pragma once

#include "career/police_campaign.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <vector>

namespace cpa
{
inline constexpr std::size_t kPoliceCareerRankCount = 16;

struct PoliceCareerRankDefinition final
{
    std::uint8_t rank = 1;
    const char* displayName = nullptr;
    const wchar_t* russianDisplayName = nullptr;
    std::uint8_t entryBin = PoliceCampaignFirstBin;
    std::uint8_t finalBin = 1;
    std::uint32_t experienceRequired = 0u;
};

struct PoliceCareerBalance final
{
    PoliceCareerBalance();
    std::size_t rankCount = 10;
    std::array<std::uint32_t, kPoliceCareerRankCount> experienceRequired{};
    std::array<std::array<char, 128>, kPoliceCareerRankCount> names{};
    std::array<std::array<wchar_t, 128>, kPoliceCareerRankCount> russianNames{};
    std::uint32_t arrestExperiencePerHeat = 1000;
    std::uint32_t raceExperiencePercent = 100;
};

class PoliceCareerProgression final
{
public:
    PoliceCareerProgression();
    PoliceCareerProgression(const PoliceCareerProgression&) = delete;
    PoliceCareerProgression& operator=(const PoliceCareerProgression&) = delete;

    static bool Configure(const PoliceCareerBalance& balance);
    static std::uint32_t GetRaceExperience(std::uint32_t cashReward);
    static const std::vector<PoliceCareerRankDefinition>& GetRanks();
    static const PoliceCareerRankDefinition* GetRankForBin(std::uint8_t currentBin);
    static const PoliceCareerRankDefinition& GetRankForExperience(std::uint32_t experience);
    static std::uint32_t GetExperienceToNextRank(std::uint32_t experience);
    static std::uint32_t GetArrestExperience(float heat);
    static std::uint32_t AddExperience(std::uint32_t experience, std::uint32_t reward);
    static std::size_t GetClosedCaseCount(std::uint8_t currentBin);

private:
    // Static policy entry points share the storage owned by CGame's career system.
    static PoliceCareerProgression& GetInstance();
    std::vector<PoliceCareerRankDefinition> MakeRanks() const;
    PoliceCareerBalance m_balance;
    std::vector<PoliceCareerRankDefinition> m_ranks;
};
} // namespace cpa
