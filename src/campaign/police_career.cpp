#include "campaign/police_career.hpp"
#include "game/game.hpp"
#include "campaign/police_campaign.hpp"

#include <cmath>
#include <limits>
#include <cstdio>
#include <cwchar>

namespace cpa
{
PoliceCareerBalance::PoliceCareerBalance()
{
    for (std::size_t i = 0; i < kPoliceCareerRankCount; ++i)
    {
        experienceRequired[i] = i * i * 10000u;
        std::snprintf(names[i].data(), names[i].size(), "Police rank %u", static_cast<unsigned>(i + 1));
        std::swprintf(russianNames[i].data(), russianNames[i].size(), L"Ранг полиции %u", i + 1);
    }
    static constexpr const char* defaults[] = {
        "Patrol Officer",
        "Senior Patrol Officer",
        "Undercover Officer",
        "Tactical Response Officer",
        "Pursuit Specialist",
        "Heavy Response Specialist",
        "Undercover Pursuit Specialist",
        "Federal Task Force Officer",
        "Federal Undercover Officer",
        "Sergeant, Major Crimes"
    };
    static constexpr const wchar_t* russianDefaults[] = {
        L"Патрульный",
        L"Старший патрульный",
        L"Офицер под прикрытием",
        L"Офицер тактической группы",
        L"Специалист по преследованию",
        L"Специалист тяжёлого подкрепления",
        L"Специалист скрытого преследования",
        L"Офицер федеральной группы",
        L"Федеральный офицер под прикрытием",
        L"Сержант отдела тяжких преступлений"
    };
    for (std::size_t i = 0; i < 10; ++i)
    {
        std::snprintf(this->names[i].data(), this->names[i].size(), "%s", defaults[i]);
        std::wcsncpy(russianNames[i].data(), russianDefaults[i], russianNames[i].size() - 1);
    }
}

PoliceCareerProgression::PoliceCareerProgression() :
    m_ranks(MakeRanks())
{
}

bool PoliceCareerProgression::Configure(const PoliceCareerBalance& balance)
{
    if (!balance.rankCount || balance.rankCount > kPoliceCareerRankCount || balance.experienceRequired[0])
    {
        return false;
    }
    for (std::size_t i = 0; i < balance.rankCount; ++i)
    {
        if ((i && balance.experienceRequired[i] <= balance.experienceRequired[i - 1]) || !balance.names[i][0] || balance
            .names[i].back() || !balance.russianNames[i][0] || balance.russianNames[i].back())
        {
            return false;
        }
    }
    Instance().m_balance = balance;
    Instance().m_ranks = Instance().MakeRanks();
    return true;
}

std::uint32_t PoliceCareerProgression::RaceExperience(std::uint32_t cashReward)
{
    const std::uint64_t reward = static_cast<std::uint64_t>(cashReward) * Instance().m_balance.raceExperiencePercent /
                                 100u;
    constexpr auto maximum = std::numeric_limits<std::uint32_t>::max();
    return reward >= maximum ? maximum : static_cast<std::uint32_t>(reward);
}

const std::vector<PoliceCareerRankDefinition>& PoliceCareerProgression::Ranks()
{
    return Instance().m_ranks;
}

const PoliceCareerRankDefinition* PoliceCareerProgression::RankForBin(std::uint8_t currentBin)
{
    if (currentBin < 1 || currentBin > PoliceCampaignFirstBin)
    {
        return nullptr;
    }
    for (const auto& rank : Ranks())
    {
        if (currentBin <= rank.entryBin && currentBin >= rank.finalBin)
        {
            return &rank;
        }
    }
    return nullptr;
}

const PoliceCareerRankDefinition& PoliceCareerProgression::RankForExperience(std::uint32_t experience)
{
    for (auto it = Instance().m_ranks.rbegin(); it != Instance().m_ranks.rend(); ++it)
    {
        if (experience >= it->experienceRequired)
        {
            return *it;
        }
    }
    return Instance().m_ranks.front();
}

std::uint32_t PoliceCareerProgression::ExperienceToNextRank(std::uint32_t experience)
{
    for (const auto& rank : Instance().m_ranks)
    {
        if (experience < rank.experienceRequired)
        {
            return rank.experienceRequired - experience;
        }
    }
    return 0u;
}

std::uint32_t PoliceCareerProgression::ArrestExperience(float heat)
{
    if (!std::isfinite(heat) || heat < 1.0f)
    {
        return 0u;
    }
    // Heat rises fractionally between pursuit levels. Only a reached level counts.
    const double reward = std::floor(static_cast<double>(heat)) * Instance().m_balance.arrestExperiencePerHeat;
    constexpr auto maximum = std::numeric_limits<std::uint32_t>::max();
    return reward >= maximum ? maximum : static_cast<std::uint32_t>(reward);
}

std::uint32_t PoliceCareerProgression::AddExperience(std::uint32_t experience, std::uint32_t reward)
{
    constexpr auto maximum = std::numeric_limits<std::uint32_t>::max();
    return reward > maximum - experience ? maximum : experience + reward;
}

std::size_t PoliceCareerProgression::ClosedCaseCount(std::uint8_t currentBin)
{
    return currentBin >= 1 && currentBin <= PoliceCampaignFirstBin
               ? static_cast<std::size_t>(PoliceCampaignFirstBin - currentBin)
               : 0u;
}

PoliceCareerProgression& PoliceCareerProgression::Instance()
{
    return *g_pGame->pCareer->pProgression;
}

std::vector<PoliceCareerRankDefinition> PoliceCareerProgression::MakeRanks() const
{
    std::vector<PoliceCareerRankDefinition> result;
    for (std::size_t i = 0; i < m_balance.rankCount; ++i)
    {
        const auto bin = static_cast<std::uint8_t>(16 - i);
        result.push_back(
            {
                static_cast<std::uint8_t>(i + 1),
                m_balance.names[i].data(),
                m_balance.russianNames[i].data(),
                bin,
                static_cast<std::uint8_t>(i + 1 == m_balance.rankCount ? 1 : bin),
                m_balance.experienceRequired[i]
            }
        );
    }
    return result;
}
} // namespace cpa
