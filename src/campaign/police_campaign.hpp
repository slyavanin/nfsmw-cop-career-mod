#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace cpa
{

inline constexpr std::uint8_t PoliceCampaignDefaultRequiredOperations = 3u;

inline constexpr std::uint8_t kInvalidCampaignIndex = 0xFFu;

inline constexpr std::size_t PoliceCampaignCaseCount = 15u;
inline constexpr std::size_t PoliceCampaignMaximumOperationsPerCase = 5u;
inline constexpr std::uint8_t PoliceCampaignFirstBin = 16u;
inline constexpr std::uint8_t PoliceCampaignCompletedBin = 1u;

enum class PoliceOperationType : std::uint8_t
{
    Intercept,
    Sweep,
    TimedContainment,
    HighRisk,
    Warrant,
};

struct PoliceOperationDefinition final
{
    const char* szId = nullptr;
    PoliceOperationType eType = PoliceOperationType::Intercept;
    // Zero keeps the operation routable through the next stock event until a
    // stable event hash has been recovered and assigned to the declaration.
    std::uint32_t nNativeEventHash = 0u;
};

struct PoliceCaseDefinition final
{
    std::uint8_t nActiveBin = PoliceCampaignFirstBin;
    const char* szSuspectId = nullptr;
    const char* szLocalizationKey = nullptr;
    std::uint8_t nRequiredOperations = PoliceCampaignDefaultRequiredOperations;
    std::array<PoliceOperationDefinition,
               PoliceCampaignMaximumOperationsPerCase>
        operations{};
};

// Police-only state. Native FEPlayerCarDB continues to own vehicle records and
// installed parts; this structure stores only deterministic campaign facts.
struct PoliceCampaignState
{
    // Story case index only; rank and vehicle access are derived from XP.
    std::uint8_t nCurrentBin = PoliceCampaignFirstBin;
    std::uint8_t nClosedCases = 0u;
    std::uint16_t nCompletedOperations = 0u;
    // Retained only to migrate pre-XP sidecars. New rewards use nExperience.
    std::uint32_t nServicePoints = 0u;
    std::array<std::uint8_t, PoliceCampaignCaseCount>
        nCompletedOperationMasks{};
    std::array<std::uint8_t,
               PoliceCampaignCaseCount *
                   PoliceCampaignMaximumOperationsPerCase>
        nBestOperationRatings{};
    std::uint16_t nCompletedWarrantMask = 0u;
    std::uint32_t nTotalArrests = 0u;
    std::uint32_t nEscapedSuspects = 0u;
    std::uint32_t nProgressGeneration = 0u;
    std::uint8_t nCampaignCompleted = 0u;
};

struct PoliceCampaignResult final
{
    bool bChanged = false;
    bool bVictory = false;
    bool bRegularOperationCompleted = false;
    bool bWarrantCompleted = false;
    bool bCaseClosed = false;
    bool bCampaignCompleted = false;
    std::uint8_t nCaseIndex = kInvalidCampaignIndex;
    std::uint8_t nOperationIndex = kInvalidCampaignIndex;
    std::uint8_t nRating = 0u;
    std::uint8_t nNewCurrentBin = PoliceCampaignFirstBin;
    std::uint32_t nAwardedExperience = 0u;
};

class PoliceCampaignDirector final
{
public:
    static const std::array<PoliceCaseDefinition,
                            PoliceCampaignCaseCount>&
        Cases();
    static const PoliceCaseDefinition* ActiveCase(
        const PoliceCampaignState& state);
    static std::size_t CaseIndexForBin(std::uint8_t nCurrentBin);
    static std::size_t CompletedRegularOperations(
        const PoliceCampaignState& state,
        std::size_t nCaseIndex);
    static bool IsWarrantUnlocked(
        const PoliceCampaignState& state);
    static PoliceCampaignResult RecordRaceResult(
        PoliceCampaignState& state,
        bool bVictory,
        std::uint8_t nArrests,
        std::uint8_t nEscapedSuspects);
    static void Normalize(PoliceCampaignState& state);
};

} // namespace cpa
