#pragma once
#include "platform/sdk.hpp"

#include <cstdint>

#include "race/race_state.hpp"
#include "race/police_objective_settings.hpp"
#include <NFSMODSDK/Game.MW05/Hud/HudWidgets.h>

namespace cpa
{
class CWorldSystem;
class CPlayerSystem;
class CUISystem;
} // namespace cpa

namespace cpa::runtime
{
class CPlatformSystem;
class CSoundSystem;
class CHudSystem;

// Borrowed only for one presentation pass. Native calls can change the world,
// so each phase re-reads native status rather than retaining a status snapshot.
struct RacePresentationContext
{
    CPlatformSystem& platform;
    CWorldSystem& world;
    CPlayerSystem& player;
    CUISystem& ui;
    CSoundSystem& sound;
    CHudSystem& hud;
    PoliceObjectiveSettings objective;
};

enum class RacePresentationStage
{
    Idle,
    BossMessage,
    BossDelay,
    VictoryFinish,
    VictoryPhoto,
    DefeatMessage,
    DefeatDelay,
    Results
};

// Owns deferred native finish/PhotoFinish/results handoff. Does not award progress.
class RaceResultsPresentation final
{
public:
    void Reset();
    void BeginObjective();
    void RecordCompletion(native::GRaceParameters* event, native::ISimable* victoryPlayer);
    void BeginPresentation(bool victory, bool bossFailure);
    bool HasPendingResults() const;
    bool IsCompletedEvent(native::GRaceParameters* event) const;
    void Update(nfs::CHudWidgetArray& hud, BossOperationState& boss, const RacePresentationContext& context);

private:
    void ShowBossResult(nfs::CHudWidgetArray& hud, BossOperationState& boss, const RacePresentationContext& context);
    void DispatchVictory(BossOperationState& boss, const RacePresentationContext& context);
    bool WaitForPhoto(const BossOperationState& boss, const RacePresentationContext& context);
    void ShowResults(nfs::CHudWidgetArray& hud, const RacePresentationContext& context);

    RacePresentationStage m_stage = RacePresentationStage::Idle;
    // Retained after the UI handoff to suppress late finish-line callbacks.
    native::GRaceParameters* m_completedEvent = nullptr;
    native::ISimable* m_pendingPlayer = nullptr;
    native::GRaceParameters* m_pendingEvent = nullptr;
    native::GRaceParameters* m_photoEvent = nullptr;
    bool m_photoSeen = false;
    bool m_finishNotified = false;
    std::uint32_t m_messageAt = 0;
};
} // namespace cpa::runtime
