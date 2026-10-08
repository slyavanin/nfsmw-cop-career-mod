#pragma once

#include "career/police_campaign_enums.hpp"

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

inline constexpr std::size_t PoliceMilestoneCount = 5u;
inline constexpr std::uint8_t PoliceRequiredMilestones = 3u;
inline constexpr std::uint16_t PoliceQuickArrestsRequired = 3u;

enum class PoliceMilestone : std::uint8_t
{
    Arrest,
    QuickArrest,
    Heat,
    RepeatArrests,
    CleanArrest
};

struct PoliceMilestoneRequirements final
{
    float maximumSeconds = 120.0f;
    float minimumHeat = 3.0f;
    std::uint16_t arrests = 3u;
    std::uint16_t quickArrests = 3u;
    std::uint8_t requiredMilestones = 3u;
    float cleanSeconds = 120.0f;
    std::uint32_t caseExperience = 5000u;
};

// Value snapshot taken while the player is participating, before native bust
// teardown. Negative duration/losses mean unavailable, never a free completion.
struct PoliceMilestoneArrest final
{
    float seconds = -1.0f;
    float heat = 0.0f;
    int copsDestroyed = -1;
    // Captured when joining; changing the menu selection cannot change a live assignment.
    std::uint8_t assignment = 0xFFu;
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
    std::array<PoliceOperationDefinition, PoliceCampaignMaximumOperationsPerCase> operations{};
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
    // Persistent per-boss records, indexed by CaseIndexForBin (Sonny through Razor).
    // nCurrentBin selects a record; changing it must never clear another case.
    std::array<std::uint8_t, PoliceCampaignCaseCount> nCompletedOperationMasks{};
    std::array<std::uint8_t, PoliceCampaignCaseCount * PoliceCampaignMaximumOperationsPerCase> nBestOperationRatings{};
    std::uint16_t nCompletedWarrantMask = 0u;
    std::uint32_t nTotalArrests = 0u;
    std::uint32_t nEscapedSuspects = 0u;
    std::uint32_t nProgressGeneration = 0u;
    std::uint8_t nCampaignCompleted = 0u;
    std::array<std::uint8_t, PoliceCampaignCaseCount> nMilestoneMasks{};
    std::array<std::uint16_t, PoliceCampaignCaseCount> nMilestoneArrests{};
    std::array<std::uint16_t, PoliceCampaignCaseCount> nQuickMilestoneArrests{};
    std::uint8_t nTrackedMilestone = 0xFFu;
    std::array<std::uint32_t, PoliceCampaignCaseCount> nCaseExperience{};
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
    static const std::array<PoliceCaseDefinition, PoliceCampaignCaseCount>& GetCases();
    static const PoliceCaseDefinition* GetActiveCase(const PoliceCampaignState& state);
    static std::size_t GetCaseIndexForBin(std::uint8_t nCurrentBin);
    static std::size_t GetCompletedRegularOperations(const PoliceCampaignState& state, std::size_t nCaseIndex);
    static bool IsWarrantUnlocked(const PoliceCampaignState& state);
    static std::uint32_t GetRequiredCaseExperience(std::uint8_t bin);
    static void ConfigureCase(std::uint8_t bin, const PoliceMilestoneRequirements& requirements);
    static PoliceMilestoneRequirements GetMilestoneRequirements(std::uint8_t bin);
    static std::size_t GetCompletedMilestones(const PoliceCampaignState& state, std::size_t caseIndex);
    static std::uint8_t RecordMilestoneArrest(PoliceCampaignState& state, const PoliceMilestoneArrest& arrest);
    static PoliceCampaignResult RecordRaceResult(
        PoliceCampaignState& state,
        bool bVictory,
        std::uint8_t nArrests,
        std::uint8_t nEscapedSuspects,
        std::uint8_t nBlacklistOpponentBin = 0u,
        bool bBossSeriesCompleted = false
    );
    static void Normalize(PoliceCampaignState& state);
};
} // namespace cpa
