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

constexpr PoliceOperationDefinition CreateOperation(const char* szId, PoliceOperationType eType)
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
                CreateOperation("SONNY_INTERCEPT", PoliceOperationType::Intercept),
                CreateOperation("SONNY_SWEEP", PoliceOperationType::Sweep),
                CreateOperation("SONNY_CONTAIN", PoliceOperationType::TimedContainment)
            }
        },
        {
            15u,
            "TAZ",
            "POLICE_CASE_TAZ",
            3u,
            {
                CreateOperation("TAZ_INTERCEPT", PoliceOperationType::Intercept),
                CreateOperation("TAZ_SWEEP", PoliceOperationType::Sweep),
                CreateOperation("TAZ_CONTAIN", PoliceOperationType::TimedContainment)
            }
        },
        {
            14u,
            "VIC",
            "POLICE_CASE_VIC",
            3u,
            {
                CreateOperation("VIC_INTERCEPT", PoliceOperationType::Intercept),
                CreateOperation("VIC_SWEEP", PoliceOperationType::Sweep),
                CreateOperation("VIC_HIGH_RISK", PoliceOperationType::HighRisk)
            }
        },
        {
            13u,
            "IZZY",
            "POLICE_CASE_IZZY",
            3u,
            {
                CreateOperation("IZZY_INTERCEPT", PoliceOperationType::Intercept),
                CreateOperation("IZZY_CONTAIN", PoliceOperationType::TimedContainment),
                CreateOperation("IZZY_HIGH_RISK", PoliceOperationType::HighRisk)
            }
        },
        {
            12u,
            "BIG_LOU",
            "POLICE_CASE_BIG_LOU",
            4u,
            {
                CreateOperation("BIG_LOU_INTERCEPT", PoliceOperationType::Intercept),
                CreateOperation("BIG_LOU_SWEEP", PoliceOperationType::Sweep),
                CreateOperation("BIG_LOU_CONTAIN", PoliceOperationType::TimedContainment),
                CreateOperation("BIG_LOU_HIGH_RISK", PoliceOperationType::HighRisk)
            }
        },
        {
            11u,
            "BARON",
            "POLICE_CASE_BARON",
            4u,
            {
                CreateOperation("BARON_INTERCEPT", PoliceOperationType::Intercept),
                CreateOperation("BARON_SWEEP", PoliceOperationType::Sweep),
                CreateOperation("BARON_CONTAIN", PoliceOperationType::TimedContainment),
                CreateOperation("BARON_HIGH_RISK", PoliceOperationType::HighRisk)
            }
        },
        {
            10u,
            "EARL",
            "POLICE_CASE_EARL",
            4u,
            {
                CreateOperation("EARL_INTERCEPT", PoliceOperationType::Intercept),
                CreateOperation("EARL_SWEEP", PoliceOperationType::Sweep),
                CreateOperation("EARL_CONTAIN", PoliceOperationType::TimedContainment),
                CreateOperation("EARL_HIGH_RISK", PoliceOperationType::HighRisk)
            }
        },
        {
            9u,
            "JEWELS",
            "POLICE_CASE_JEWELS",
            4u,
            {
                CreateOperation("JEWELS_INTERCEPT", PoliceOperationType::Intercept),
                CreateOperation("JEWELS_SWEEP", PoliceOperationType::Sweep),
                CreateOperation("JEWELS_CONTAIN", PoliceOperationType::TimedContainment),
                CreateOperation("JEWELS_HIGH_RISK", PoliceOperationType::HighRisk)
            }
        },
        {
            8u,
            "KAZE",
            "POLICE_CASE_KAZE",
            5u,
            {
                CreateOperation("KAZE_INTERCEPT", PoliceOperationType::Intercept),
                CreateOperation("KAZE_SWEEP", PoliceOperationType::Sweep),
                CreateOperation("KAZE_CONTAIN", PoliceOperationType::TimedContainment),
                CreateOperation("KAZE_HIGH_RISK_A", PoliceOperationType::HighRisk),
                CreateOperation("KAZE_HIGH_RISK_B", PoliceOperationType::HighRisk)
            }
        },
        {
            7u,
            "MING",
            "POLICE_CASE_MING",
            5u,
            {
                CreateOperation("MING_INTERCEPT", PoliceOperationType::Intercept),
                CreateOperation("MING_SWEEP", PoliceOperationType::Sweep),
                CreateOperation("MING_CONTAIN", PoliceOperationType::TimedContainment),
                CreateOperation("MING_HIGH_RISK_A", PoliceOperationType::HighRisk),
                CreateOperation("MING_HIGH_RISK_B", PoliceOperationType::HighRisk)
            }
        },
        {
            6u,
            "WEBSTER",
            "POLICE_CASE_WEBSTER",
            5u,
            {
                CreateOperation("WEBSTER_INTERCEPT", PoliceOperationType::Intercept),
                CreateOperation("WEBSTER_SWEEP", PoliceOperationType::Sweep),
                CreateOperation("WEBSTER_CONTAIN", PoliceOperationType::TimedContainment),
                CreateOperation("WEBSTER_HIGH_RISK_A", PoliceOperationType::HighRisk),
                CreateOperation("WEBSTER_HIGH_RISK_B", PoliceOperationType::HighRisk)
            }
        },
        {
            5u,
            "JV",
            "POLICE_CASE_JV",
            5u,
            {
                CreateOperation("JV_INTERCEPT", PoliceOperationType::Intercept),
                CreateOperation("JV_SWEEP", PoliceOperationType::Sweep),
                CreateOperation("JV_CONTAIN", PoliceOperationType::TimedContainment),
                CreateOperation("JV_HIGH_RISK_A", PoliceOperationType::HighRisk),
                CreateOperation("JV_HIGH_RISK_B", PoliceOperationType::HighRisk)
            }
        },
        {
            4u,
            "RONNIE",
            "POLICE_CASE_RONNIE",
            5u,
            {
                CreateOperation("RONNIE_INTERCEPT", PoliceOperationType::Intercept),
                CreateOperation("RONNIE_SWEEP", PoliceOperationType::Sweep),
                CreateOperation("RONNIE_CONTAIN", PoliceOperationType::TimedContainment),
                CreateOperation("RONNIE_HIGH_RISK_A", PoliceOperationType::HighRisk),
                CreateOperation("RONNIE_HIGH_RISK_B", PoliceOperationType::HighRisk)
            }
        },
        {
            3u,
            "BULL",
            "POLICE_CASE_BULL",
            5u,
            {
                CreateOperation("BULL_INTERCEPT", PoliceOperationType::Intercept),
                CreateOperation("BULL_SWEEP", PoliceOperationType::Sweep),
                CreateOperation("BULL_CONTAIN", PoliceOperationType::TimedContainment),
                CreateOperation("BULL_HIGH_RISK_A", PoliceOperationType::HighRisk),
                CreateOperation("BULL_HIGH_RISK_B", PoliceOperationType::HighRisk)
            }
        },
        {
            2u,
            "RAZOR",
            "POLICE_CASE_RAZOR",
            5u,
            {
                CreateOperation("RAZOR_INTERCEPT", PoliceOperationType::Intercept),
                CreateOperation("RAZOR_SWEEP", PoliceOperationType::Sweep),
                CreateOperation("RAZOR_CONTAIN", PoliceOperationType::TimedContainment),
                CreateOperation("RAZOR_HIGH_RISK_A", PoliceOperationType::HighRisk),
                CreateOperation("RAZOR_HIGH_RISK_B", PoliceOperationType::HighRisk)
            }
        },
    }
};

std::uint32_t AddSaturating(std::uint32_t nLeft, std::uint32_t nRight)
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

std::uint8_t CalculateRatingForResult(std::uint8_t nArrests, std::uint8_t nEscapedSuspects)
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

const std::array<PoliceCaseDefinition, PoliceCampaignCaseCount>& PoliceCampaignDirector::GetCases()
{
    return kCases;
}

const PoliceCaseDefinition* PoliceCampaignDirector::GetActiveCase(const PoliceCampaignState& state)
{
    const std::size_t nIndex = GetCaseIndexForBin(state.nCurrentBin);
    return nIndex < GetCases().size() ? &GetCases()[nIndex] : nullptr;
}

std::size_t PoliceCampaignDirector::GetCaseIndexForBin(std::uint8_t nCurrentBin)
{
    if (nCurrentBin < kLastActiveCaseBin || nCurrentBin > PoliceCampaignFirstBin)
    {
        return PoliceCampaignCaseCount;
    }
    return static_cast<std::size_t>(PoliceCampaignFirstBin - nCurrentBin);
}

std::size_t PoliceCampaignDirector::GetCompletedRegularOperations(const PoliceCampaignState& state, std::size_t nCaseIndex)
{
    if (nCaseIndex >= PoliceCampaignCaseCount)
    {
        return 0u;
    }
    return CountBits(state.nCompletedOperationMasks[nCaseIndex]);
}

bool PoliceCampaignDirector::IsWarrantUnlocked(const PoliceCampaignState& state)
{
    const std::size_t nIndex = GetCaseIndexForBin(state.nCurrentBin);
    const PoliceCaseDefinition* const pCase = GetActiveCase(state);
    return pCase && GetCompletedRegularOperations(state, nIndex) >= pCase->nRequiredOperations &&
           GetCompletedMilestones(state, nIndex) >= GetMilestoneRequirements(state.nCurrentBin).requiredMilestones && state.
           nCaseExperience[nIndex] >= GetRequiredCaseExperience(state.nCurrentBin);
}

std::uint32_t PoliceCampaignDirector::GetRequiredCaseExperience(std::uint8_t bin)
{
    const auto index = GetCaseIndexForBin(bin);
    return index < PoliceCampaignCaseCount ? caseRequirements[index].caseExperience : 0u;
}

void PoliceCampaignDirector::ConfigureCase(std::uint8_t bin, const PoliceMilestoneRequirements& requirements)
{
    const auto index = GetCaseIndexForBin(bin);
    if (index < PoliceCampaignCaseCount)
    {
        caseRequirements[index] = requirements;
    }
}

PoliceMilestoneRequirements PoliceCampaignDirector::GetMilestoneRequirements(std::uint8_t bin)
{
    const auto index = GetCaseIndexForBin(bin);
    return index < PoliceCampaignCaseCount ? caseRequirements[index] : PoliceMilestoneRequirements{};
}

std::size_t PoliceCampaignDirector::GetCompletedMilestones(const PoliceCampaignState& state, std::size_t index)
{
    return index < PoliceCampaignCaseCount ? CountBits(state.nMilestoneMasks[index] & 0x1Fu) : 0u;
}

std::uint8_t PoliceCampaignDirector::RecordMilestoneArrest(
    PoliceCampaignState& state,
    const PoliceMilestoneArrest& arrest
)
{
    const auto index = GetCaseIndexForBin(state.nCurrentBin);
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
    const auto requirements = GetMilestoneRequirements(state.nCurrentBin);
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
    state.nEscapedSuspects = AddSaturating(state.nEscapedSuspects, nEscapedSuspects);
    result.bChanged = state.nEscapedSuspects != nOldEscapes;

    const std::size_t nCaseIndex = GetCaseIndexForBin(state.nCurrentBin);
    const PoliceCaseDefinition* const pCase = GetActiveCase(state);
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
    result.nRating = CalculateRatingForResult(nArrests, nEscapedSuspects);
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
    const std::size_t nActiveCaseIndex = GetCaseIndexForBin(state.nCurrentBin);
    std::uint16_t nClosedWarrantMask = 0u;
    std::uint16_t nKnownCompletedOperations = 0u;

    for (std::size_t nCaseIndex = 0u; nCaseIndex < PoliceCampaignCaseCount; ++nCaseIndex)
    {
        const auto& definition = GetCases()[nCaseIndex];
        state.nMilestoneMasks[nCaseIndex] &= 0x1Fu;
        // Preserve completed rapid interceptions from older profiles.
        state.nQuickMilestoneArrests[nCaseIndex] = (state.nMilestoneMasks[nCaseIndex] & (
                                                        1u << static_cast<unsigned>(PoliceMilestone::QuickArrest)))
                                                       ? GetMilestoneRequirements(definition.nActiveBin).quickArrests
                                                       : std::min(
                                                           state.nQuickMilestoneArrests[nCaseIndex],
                                                           GetMilestoneRequirements(definition.nActiveBin).quickArrests
                                                       );
        state.nMilestoneArrests[nCaseIndex] = std::min(
            state.nMilestoneArrests[nCaseIndex],
            GetMilestoneRequirements(definition.nActiveBin).arrests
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
        const auto& active = GetCases()[nActiveCaseIndex];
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
