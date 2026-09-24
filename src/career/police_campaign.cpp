#include "career/police_campaign.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace cpa
{
namespace
{
std::array<PoliceMilestoneRequirements, PoliceCampaignCaseCount> caseRequirements = []
{
    std::array<PoliceMilestoneRequirements, PoliceCampaignCaseCount> values{};
    for (std::size_t i = 0; i < values.size(); ++i)
    {
        values[i].caseExperience = 5000u + 2500u * static_cast<unsigned>(i);
        values[i].minimumHeat = 3.0f + static_cast<float>(i / 5u);
        values[i].arrests = static_cast<std::uint16_t>(3u + i / 5u);
    }
    return values;
}();
constexpr std::uint8_t kMaximumOperationRating = 3u;
constexpr std::uint8_t kIntermediateOperationRating = 2u;
constexpr std::uint8_t kLastActiveCaseBin = 2u;

constexpr PoliceOperationDefinition Operation(const char* szId, PoliceOperationType eType)
{
    return {szId, eType, 0u};
}

constexpr std::array<PoliceCaseDefinition, PoliceCampaignCaseCount> kCases{
    {
        {
            16u,
            "SONNY",
            "POLICE_CASE_SONNY",
            3u,
            {
                Operation("SONNY_INTERCEPT", PoliceOperationType::Intercept),
                Operation("SONNY_SWEEP", PoliceOperationType::Sweep),
                Operation("SONNY_CONTAIN", PoliceOperationType::TimedContainment)
            }
        },
        {
            15u,
            "TAZ",
            "POLICE_CASE_TAZ",
            3u,
            {
                Operation("TAZ_INTERCEPT", PoliceOperationType::Intercept),
                Operation("TAZ_SWEEP", PoliceOperationType::Sweep),
                Operation("TAZ_CONTAIN", PoliceOperationType::TimedContainment)
            }
        },
        {
            14u,
            "VIC",
            "POLICE_CASE_VIC",
            3u,
            {
                Operation("VIC_INTERCEPT", PoliceOperationType::Intercept),
                Operation("VIC_SWEEP", PoliceOperationType::Sweep),
                Operation("VIC_HIGH_RISK", PoliceOperationType::HighRisk)
            }
        },
        {
            13u,
            "IZZY",
            "POLICE_CASE_IZZY",
            3u,
            {
                Operation("IZZY_INTERCEPT", PoliceOperationType::Intercept),
                Operation("IZZY_CONTAIN", PoliceOperationType::TimedContainment),
                Operation("IZZY_HIGH_RISK", PoliceOperationType::HighRisk)
            }
        },
        {
            12u,
            "BIG_LOU",
            "POLICE_CASE_BIG_LOU",
            4u,
            {
                Operation("BIG_LOU_INTERCEPT", PoliceOperationType::Intercept),
                Operation("BIG_LOU_SWEEP", PoliceOperationType::Sweep),
                Operation("BIG_LOU_CONTAIN", PoliceOperationType::TimedContainment),
                Operation("BIG_LOU_HIGH_RISK", PoliceOperationType::HighRisk)
            }
        },
        {
            11u,
            "BARON",
            "POLICE_CASE_BARON",
            4u,
            {
                Operation("BARON_INTERCEPT", PoliceOperationType::Intercept),
                Operation("BARON_SWEEP", PoliceOperationType::Sweep),
                Operation("BARON_CONTAIN", PoliceOperationType::TimedContainment),
                Operation("BARON_HIGH_RISK", PoliceOperationType::HighRisk)
            }
        },
        {
            10u,
            "EARL",
            "POLICE_CASE_EARL",
            4u,
            {
                Operation("EARL_INTERCEPT", PoliceOperationType::Intercept),
                Operation("EARL_SWEEP", PoliceOperationType::Sweep),
                Operation("EARL_CONTAIN", PoliceOperationType::TimedContainment),
                Operation("EARL_HIGH_RISK", PoliceOperationType::HighRisk)
            }
        },
        {
            9u,
            "JEWELS",
            "POLICE_CASE_JEWELS",
            4u,
            {
                Operation("JEWELS_INTERCEPT", PoliceOperationType::Intercept),
                Operation("JEWELS_SWEEP", PoliceOperationType::Sweep),
                Operation("JEWELS_CONTAIN", PoliceOperationType::TimedContainment),
                Operation("JEWELS_HIGH_RISK", PoliceOperationType::HighRisk)
            }
        },
        {
            8u,
            "KAZE",
            "POLICE_CASE_KAZE",
            5u,
            {
                Operation("KAZE_INTERCEPT", PoliceOperationType::Intercept),
                Operation("KAZE_SWEEP", PoliceOperationType::Sweep),
                Operation("KAZE_CONTAIN", PoliceOperationType::TimedContainment),
                Operation("KAZE_HIGH_RISK_A", PoliceOperationType::HighRisk),
                Operation("KAZE_HIGH_RISK_B", PoliceOperationType::HighRisk)
            }
        },
        {
            7u,
            "MING",
            "POLICE_CASE_MING",
            5u,
            {
                Operation("MING_INTERCEPT", PoliceOperationType::Intercept),
                Operation("MING_SWEEP", PoliceOperationType::Sweep),
                Operation("MING_CONTAIN", PoliceOperationType::TimedContainment),
                Operation("MING_HIGH_RISK_A", PoliceOperationType::HighRisk),
                Operation("MING_HIGH_RISK_B", PoliceOperationType::HighRisk)
            }
        },
        {
            6u,
            "WEBSTER",
            "POLICE_CASE_WEBSTER",
            5u,
            {
                Operation("WEBSTER_INTERCEPT", PoliceOperationType::Intercept),
                Operation("WEBSTER_SWEEP", PoliceOperationType::Sweep),
                Operation("WEBSTER_CONTAIN", PoliceOperationType::TimedContainment),
                Operation("WEBSTER_HIGH_RISK_A", PoliceOperationType::HighRisk),
                Operation("WEBSTER_HIGH_RISK_B", PoliceOperationType::HighRisk)
            }
        },
        {
            5u,
            "JV",
            "POLICE_CASE_JV",
            5u,
            {
                Operation("JV_INTERCEPT", PoliceOperationType::Intercept),
                Operation("JV_SWEEP", PoliceOperationType::Sweep),
                Operation("JV_CONTAIN", PoliceOperationType::TimedContainment),
                Operation("JV_HIGH_RISK_A", PoliceOperationType::HighRisk),
                Operation("JV_HIGH_RISK_B", PoliceOperationType::HighRisk)
            }
        },
        {
            4u,
            "RONNIE",
            "POLICE_CASE_RONNIE",
            5u,
            {
                Operation("RONNIE_INTERCEPT", PoliceOperationType::Intercept),
                Operation("RONNIE_SWEEP", PoliceOperationType::Sweep),
                Operation("RONNIE_CONTAIN", PoliceOperationType::TimedContainment),
                Operation("RONNIE_HIGH_RISK_A", PoliceOperationType::HighRisk),
                Operation("RONNIE_HIGH_RISK_B", PoliceOperationType::HighRisk)
            }
        },
        {
            3u,
            "BULL",
            "POLICE_CASE_BULL",
            5u,
            {
                Operation("BULL_INTERCEPT", PoliceOperationType::Intercept),
                Operation("BULL_SWEEP", PoliceOperationType::Sweep),
                Operation("BULL_CONTAIN", PoliceOperationType::TimedContainment),
                Operation("BULL_HIGH_RISK_A", PoliceOperationType::HighRisk),
                Operation("BULL_HIGH_RISK_B", PoliceOperationType::HighRisk)
            }
        },
        {
            2u,
            "RAZOR",
            "POLICE_CASE_RAZOR",
            5u,
            {
                Operation("RAZOR_INTERCEPT", PoliceOperationType::Intercept),
                Operation("RAZOR_SWEEP", PoliceOperationType::Sweep),
                Operation("RAZOR_CONTAIN", PoliceOperationType::TimedContainment),
                Operation("RAZOR_HIGH_RISK_A", PoliceOperationType::HighRisk),
                Operation("RAZOR_HIGH_RISK_B", PoliceOperationType::HighRisk)
            }
        },
    }
};

std::uint32_t SaturatingAdd(std::uint32_t nLeft, std::uint32_t nRight)
{
    constexpr std::uint32_t nMaximum = std::numeric_limits<std::uint32_t>::max();
    return nLeft > nMaximum - nRight ? nMaximum : nLeft + nRight;
}

std::uint8_t CountBits(std::uint8_t nValue)
{
    std::uint8_t nCount = 0u;
    while (nValue != 0u)
    {
        nCount = static_cast<std::uint8_t>(nCount + (nValue & 1u));
        nValue = static_cast<std::uint8_t>(nValue >> 1u);
    }
    return nCount;
}

std::uint8_t RatingForResult(std::uint8_t nArrests, std::uint8_t nEscapedSuspects)
{
    if (nEscapedSuspects != 0u)
    {
        return 1u;
    }
    if (nArrests >= kMaximumOperationRating)
    {
        return kMaximumOperationRating;
    }
    if (nArrests >= kIntermediateOperationRating)
    {
        return kIntermediateOperationRating;
    }
    return 1u;
}
} // namespace

const std::array<PoliceCaseDefinition, PoliceCampaignCaseCount>& PoliceCampaignDirector::Cases()
{
    return kCases;
}

const PoliceCaseDefinition* PoliceCampaignDirector::ActiveCase(const PoliceCampaignState& state)
{
    const std::size_t nIndex = CaseIndexForBin(state.nCurrentBin);
    return nIndex < Cases().size() ? &Cases()[nIndex] : nullptr;
}

std::size_t PoliceCampaignDirector::CaseIndexForBin(std::uint8_t nCurrentBin)
{
    if (nCurrentBin < kLastActiveCaseBin || nCurrentBin > PoliceCampaignFirstBin)
    {
        return PoliceCampaignCaseCount;
    }
    return static_cast<std::size_t>(PoliceCampaignFirstBin - nCurrentBin);
}

std::size_t PoliceCampaignDirector::CompletedRegularOperations(const PoliceCampaignState& state, std::size_t nCaseIndex)
{
    if (nCaseIndex >= PoliceCampaignCaseCount)
    {
        return 0u;
    }
    return CountBits(state.nCompletedOperationMasks[nCaseIndex]);
}

bool PoliceCampaignDirector::IsWarrantUnlocked(const PoliceCampaignState& state)
{
    const std::size_t nIndex = CaseIndexForBin(state.nCurrentBin);
    const PoliceCaseDefinition* const pCase = ActiveCase(state);
    return pCase && CompletedRegularOperations(state, nIndex) >= pCase->nRequiredOperations &&
           CompletedMilestones(state, nIndex) >= MilestoneRequirements(state.nCurrentBin).requiredMilestones && state.
           nCaseExperience[nIndex] >= RequiredCaseExperience(state.nCurrentBin);
}

std::uint32_t PoliceCampaignDirector::RequiredCaseExperience(std::uint8_t bin)
{
    const auto index = CaseIndexForBin(bin);
    return index < PoliceCampaignCaseCount ? caseRequirements[index].caseExperience : 0u;
}

void PoliceCampaignDirector::ConfigureCase(std::uint8_t bin, const PoliceMilestoneRequirements& requirements)
{
    const auto index = CaseIndexForBin(bin);
    if (index < PoliceCampaignCaseCount)
    {
        caseRequirements[index] = requirements;
    }
}

PoliceMilestoneRequirements PoliceCampaignDirector::MilestoneRequirements(std::uint8_t bin)
{
    const auto index = CaseIndexForBin(bin);
    return index < PoliceCampaignCaseCount ? caseRequirements[index] : PoliceMilestoneRequirements{};
}

std::size_t PoliceCampaignDirector::CompletedMilestones(const PoliceCampaignState& state, std::size_t index)
{
    return index < PoliceCampaignCaseCount ? CountBits(state.nMilestoneMasks[index] & 0x1Fu) : 0u;
}

std::uint8_t PoliceCampaignDirector::RecordMilestoneArrest(
    PoliceCampaignState& state,
    const PoliceMilestoneArrest& arrest
)
{
    const auto index = CaseIndexForBin(state.nCurrentBin);
    if (index >= PoliceCampaignCaseCount)
    {
        return 0u;
    }
    if (arrest.assignment >= PoliceMilestoneCount)
    {
        return 0u;
    }
    const auto bit = static_cast<std::uint8_t>(1u << arrest.assignment);
    auto& mask = state.nMilestoneMasks[index];
    if (mask & bit)
    {
        return 0u;
    }
    const auto requirements = MilestoneRequirements(state.nCurrentBin);
    const bool timed = std::isfinite(arrest.seconds) && arrest.seconds > 0.0f;
    bool complete = false;
    switch (static_cast<PoliceMilestone>(arrest.assignment))
    {
    case PoliceMilestone::Arrest:
        complete = true;
        break;
    case PoliceMilestone::QuickArrest:
        if (timed && arrest.seconds <= requirements.maximumSeconds && state.nQuickMilestoneArrests[index] < requirements
            .quickArrests)
        {
            ++state.nQuickMilestoneArrests[index];
        }
        complete = state.nQuickMilestoneArrests[index] >= requirements.quickArrests;
        break;
    case PoliceMilestone::Heat:
        complete = std::isfinite(arrest.heat) && arrest.heat >= requirements.minimumHeat;
        break;
    case PoliceMilestone::RepeatArrests:
        if (state.nMilestoneArrests[index] < requirements.arrests)
        {
            ++state.nMilestoneArrests[index];
        }
        complete = state.nMilestoneArrests[index] >= requirements.arrests;
        break;
    case PoliceMilestone::CleanArrest:
        complete = timed && arrest.seconds >= requirements.cleanSeconds && arrest.copsDestroyed == 0;
        break;
    }
    if (complete)
    {
        mask |= bit;
        if (state.nTrackedMilestone == arrest.assignment)
        {
            state.nTrackedMilestone = 0xFFu;
        }
    }
    ++state.nProgressGeneration;
    return complete ? bit : 0u;
}

PoliceCampaignResult PoliceCampaignDirector::RecordRaceResult(
    PoliceCampaignState& state,
    bool bVictory,
    std::uint8_t nArrests,
    std::uint8_t nEscapedSuspects,
    std::uint8_t nBlacklistOpponentBin,
    bool bBossSeriesCompleted
)
{
    Normalize(state);
    PoliceCampaignResult result{};
    result.bVictory = bVictory;
    result.nNewCurrentBin = state.nCurrentBin;

    const std::uint32_t nOldEscapes = state.nEscapedSuspects;
    state.nEscapedSuspects = SaturatingAdd(state.nEscapedSuspects, nEscapedSuspects);
    result.bChanged = state.nEscapedSuspects != nOldEscapes;

    const std::size_t nCaseIndex = CaseIndexForBin(state.nCurrentBin);
    const PoliceCaseDefinition* const pCase = ActiveCase(state);
    if (!bVictory || !pCase || nCaseIndex >= PoliceCampaignCaseCount)
    {
        if (result.bChanged)
        {
            ++state.nProgressGeneration;
        }
        result.bCampaignCompleted = state.nCampaignCompleted != 0u;
        return result;
    }

    result.nCaseIndex = static_cast<std::uint8_t>(nCaseIndex);
    result.nRating = RatingForResult(nArrests, nEscapedSuspects);
    const std::uint8_t nRequiredMask = static_cast<std::uint8_t>((1u << pCase->nRequiredOperations) - 1u);
    std::uint8_t& nCompletedMask = state.nCompletedOperationMasks[nCaseIndex];

    if (!nBlacklistOpponentBin && (nCompletedMask & nRequiredMask) != nRequiredMask)
    {
        for (std::uint8_t nOperation = 0u; nOperation < pCase->nRequiredOperations; ++nOperation)
        {
            const std::uint8_t nBit = static_cast<std::uint8_t>(1u << nOperation);
            if ((nCompletedMask & nBit) != 0u)
            {
                continue;
            }
            nCompletedMask = static_cast<std::uint8_t>(nCompletedMask | nBit);
            const std::size_t nRatingIndex = nCaseIndex * PoliceCampaignMaximumOperationsPerCase + nOperation;
            state.nBestOperationRatings[nRatingIndex] = std::max(
                state.nBestOperationRatings[nRatingIndex],
                result.nRating
            );
            result.nOperationIndex = nOperation;
            result.bRegularOperationCompleted = true;
            break;
        }
    }
    // The frontend already authorized this native rival challenge from the
    // displayed requirements. Do not reject its result using a different
    // police operation counter after the rival has been arrested.
    else if (bBossSeriesCompleted && nBlacklistOpponentBin + 1u == state.nCurrentBin)
    {
        const std::uint16_t nWarrantBit = static_cast<std::uint16_t>(1u << nCaseIndex);
        if ((state.nCompletedWarrantMask & nWarrantBit) == 0u)
        {
            state.nCompletedWarrantMask = static_cast<std::uint16_t>(state.nCompletedWarrantMask | nWarrantBit);
            result.bWarrantCompleted = true;
            result.bCaseClosed = true;
            state.nCurrentBin = static_cast<std::uint8_t>(state.nCurrentBin - 1u);
            state.nTrackedMilestone = 0xFFu;
            // Every case owns its saved progress. Advancing only selects the
            // next record; a fresh profile already initializes every record to zero.
            state.nClosedCases = static_cast<std::uint8_t>(PoliceCampaignFirstBin - state.nCurrentBin);
            if (state.nCurrentBin == PoliceCampaignCompletedBin)
            {
                state.nCampaignCompleted = 1u;
                result.bCampaignCompleted = true;
            }
        }
    }

    if (result.bRegularOperationCompleted || result.bWarrantCompleted)
    {
        if (state.nCompletedOperations != std::numeric_limits<std::uint16_t>::max())
        {
            ++state.nCompletedOperations;
        }
        result.bChanged = true;
    }
    if (result.bChanged)
    {
        ++state.nProgressGeneration;
    }
    result.nNewCurrentBin = state.nCurrentBin;
    result.bCampaignCompleted = state.nCampaignCompleted != 0u;
    return result;
}

void PoliceCampaignDirector::Normalize(PoliceCampaignState& state)
{
    if (state.nCurrentBin < PoliceCampaignCompletedBin || state.nCurrentBin > PoliceCampaignFirstBin)
    {
        state.nCurrentBin = PoliceCampaignFirstBin;
    }
    state.nClosedCases = static_cast<std::uint8_t>(PoliceCampaignFirstBin - state.nCurrentBin);
    state.nCampaignCompleted = state.nCurrentBin == PoliceCampaignCompletedBin ? 1u : 0u;
    if (state.nTrackedMilestone >= PoliceMilestoneCount || state.nCampaignCompleted)
    {
        state.nTrackedMilestone = 0xFFu;
    }

    const std::uint16_t nLegacyCompletedOperations = state.nCompletedOperations;
    const std::size_t nActiveCaseIndex = CaseIndexForBin(state.nCurrentBin);
    std::uint16_t nClosedWarrantMask = 0u;
    std::uint16_t nKnownCompletedOperations = 0u;

    for (std::size_t nCaseIndex = 0u; nCaseIndex < PoliceCampaignCaseCount; ++nCaseIndex)
    {
        const auto& definition = Cases()[nCaseIndex];
        state.nMilestoneMasks[nCaseIndex] &= 0x1Fu;
        // Preserve completed rapid interceptions from older profiles.
        state.nQuickMilestoneArrests[nCaseIndex] = (state.nMilestoneMasks[nCaseIndex] & (
                                                        1u << static_cast<unsigned>(PoliceMilestone::QuickArrest)))
                                                       ? MilestoneRequirements(definition.nActiveBin).quickArrests
                                                       : std::min(
                                                           state.nQuickMilestoneArrests[nCaseIndex],
                                                           MilestoneRequirements(definition.nActiveBin).quickArrests
                                                       );
        state.nMilestoneArrests[nCaseIndex] = std::min(
            state.nMilestoneArrests[nCaseIndex],
            MilestoneRequirements(definition.nActiveBin).arrests
        );
        // Normalize values within their own case without clearing inactive
        // records or manufacturing milestone completions from story position.
        const std::uint8_t nAllowedMask = static_cast<std::uint8_t>((1u << definition.nRequiredOperations) - 1u);
        state.nCompletedOperationMasks[nCaseIndex] = static_cast<std::uint8_t>(
            state.nCompletedOperationMasks[nCaseIndex] & nAllowedMask);
        if (nCaseIndex < state.nClosedCases)
        {
            state.nCompletedOperationMasks[nCaseIndex] = nAllowedMask;
            nClosedWarrantMask = static_cast<std::uint16_t>(
                nClosedWarrantMask | static_cast<std::uint16_t>(1u << nCaseIndex));
        }
        nKnownCompletedOperations = static_cast<std::uint16_t>(nKnownCompletedOperations + CountBits(
                                                                   state.nCompletedOperationMasks[nCaseIndex]
                                                               ));
    }
    state.nCompletedWarrantMask = nClosedWarrantMask;
    nKnownCompletedOperations = static_cast<std::uint16_t>(nKnownCompletedOperations + state.nClosedCases);

    // Versions 1 and 2 only had one aggregate operation counter. Preserve as
    // much of that active-case progress as the declaration can represent.
    if (nActiveCaseIndex < PoliceCampaignCaseCount && nLegacyCompletedOperations > nKnownCompletedOperations)
    {
        const auto& active = Cases()[nActiveCaseIndex];
        std::uint16_t nRemaining = static_cast<std::uint16_t>(nLegacyCompletedOperations - nKnownCompletedOperations);
        for (std::uint8_t nOperation = 0u; nOperation < active.nRequiredOperations && nRemaining != 0u; ++nOperation)
        {
            const std::uint8_t nBit = static_cast<std::uint8_t>(1u << nOperation);
            if ((state.nCompletedOperationMasks[nActiveCaseIndex] & nBit) != 0u)
            {
                continue;
            }
            state.nCompletedOperationMasks[nActiveCaseIndex] = static_cast<std::uint8_t>(
                state.nCompletedOperationMasks[nActiveCaseIndex] | nBit);
            ++nKnownCompletedOperations;
            --nRemaining;
        }
    }
    state.nCompletedOperations = nKnownCompletedOperations;
}
} // namespace cpa
