#include "platform/mw05/types.hpp"
#include "audio/audio_manager.hpp"
#include "audio/speech/speech_objects.hpp"
#include "platform/mw05/music_flow.hpp"
#include "audio/music/interactive_music.hpp"
#include "audio/music/music_flow.hpp"
#include "game/game.hpp"
#include "platform/mw05/virtual_slots.hpp"
#include "platform/platform_constants.hpp"

#include <windows.h>

#include <algorithm>
#include <cstdint>
#include <cstring>

#include "platform/calling_conventions.hpp"
#include "platform/game_memory.hpp"
#include "platform/mw05/executable_profile.hpp"
#include "platform/mw05/native.hpp"
#include "pursuit/pursuit.hpp"

namespace cpa::nfs
{
namespace
{
using MusicFlow = game::mw05::MusicFlow;
using StopInteractiveMusicFn = void(CPA_THISCALL*)(native::MusicFlow*);
constexpr std::size_t kMusicFlowDiscoveryBudget = 1024u * 1024u;
constexpr DWORD kMusicFlowDiscoverySweepIntervalMs = 1000u;

// Discovery reads pointer-sized vtable addresses, so scan only aligned slots.
constexpr std::uintptr_t AlignUpToPointer(std::uintptr_t address)
{
    constexpr std::uintptr_t mask = alignof(void*) - 1;
    return (address + mask) & ~mask;
}

constexpr std::uintptr_t AlignDownToPointer(std::uintptr_t address)
{
    constexpr std::uintptr_t mask = alignof(void*) - 1;
    return address & ~mask;
}

bool IsReadableRegion(const MEMORY_BASIC_INFORMATION& region)
{
    if (region.State != MEM_COMMIT || (region.Protect & PAGE_GUARD) != 0 || (region.Protect & PAGE_NOACCESS) != 0)
    {
        return false;
    }

    const DWORD protection = region.Protect & platform::PageProtectionMask;
    return protection == PAGE_READONLY || protection == PAGE_READWRITE || protection == PAGE_WRITECOPY || protection ==
           PAGE_EXECUTE_READ || protection == PAGE_EXECUTE_READWRITE || protection == PAGE_EXECUTE_WRITECOPY;
}

template <std::size_t Size>
bool MatchesNativeCode(std::uintptr_t preferredAddress, const std::uint8_t (&expected)[Size])
{
    const auto address = reinterpret_cast<const void*>(GameMemory::Rebase(preferredAddress));
    return GameMemory::IsReadable(address, Size) && std::memcmp(address, expected, Size) == 0;
}

bool IsAudioPaused()
{
    const auto* flags = reinterpret_cast<const std::uint32_t*>(GameMemory::Rebase(
        game::address::global::SoundControlFlags
    ));
    return GameMemory::IsReadable(flags, sizeof(*flags)) && (*flags & game::sound_control_flag::PauseMenu) != 0;
}
} // namespace

void CInteractiveMusicFlow::SetStopInteractiveOriginal(StopInteractiveMusicFn original)
{
    // Supplied only after the hook installer validates the native prologue
    // and installs its trampoline. Keep it across pursuit/session resets.
    m_pStopInteractiveOriginal = original;
}

SInteractiveMusicFlowUpdate CInteractiveMusicFlow::Synchronize(
    native::IActivity* pSoundAiActivity,
    const contracts::PursuitMusicRequest& update
)
{
    if (update.m_bRelease)
    {
        return Release(pSoundAiActivity);
    }

    SInteractiveMusicFlowUpdate result{};
    if (!update.m_bPublish || !update.m_pPursuit)
    {
        // Maintaining the lease between race targets intentionally performs
        // no write. This leaves MusicFlow free to play its native Busted or
        // Evaded transition without resurrecting the completed pursuit.
        return result;
    }

    native::SoundAI* pSoundAi = g_pGame->pSound->pSpeech->ResolvePrimary(pSoundAiActivity);
    // Rebind SoundAI below without restarting the score when cycling racers
    // in the same world. Only a race exit replaces the native score context.
    if (m_bPreviousRaceWorld && !update.m_bRaceWorld)
    {
        m_bScoreRestartPending = true;
    }
    m_bPreviousRaceWorld = update.m_bRaceWorld;
    if (!pSoundAi || !IPursuitView(update.m_pPursuit).IsValid())
    {
        return result;
    }

    result.m_bAttempted = true;
    result.m_pSoundAi = pSoundAi;
    result.m_pPursuit = update.m_pPursuit;

    native::IPursuit* pAiPursuit = SoundAIView(pSoundAi).GetAiPursuit();
    if (SoundAIView(pSoundAi).GetPursuit() != update.m_pPursuit && pAiPursuit != update.m_pPursuit)
    {
        // SoundAI must first accept the AI-racer pursuit through its native
        // activity. Never manufacture a pointer that its SyncPursuit pass has
        // not observed.
        return result;
    }

    const bool bNewPursuit = update.m_bRebind || m_pPublishedPursuit != update.m_pPursuit;

    result.m_nPreviousState = SoundAIView(pSoundAi).GetPursuitState();
    result.m_nPreviousFocus = SoundAIView(pSoundAi).GetFocus();

    SoundAIView(pSoundAi).SetPursuit(update.m_pPursuit);
    if (bNewPursuit)
    {
        SoundAIView(pSoundAi).SetFlags(SoundAIView(pSoundAi).GetFlags() & (~game::layout::SoundAiFlagBusted));
        // A rebind can select a racer already in cooldown. Keep the native
        // search phase; its producer owns both intensity and stem transitions.
        if (!update.m_bPursuitInCooldown)
        {
            SoundAIView(pSoundAi).SetFocus(game::layout::SoundAiFocusPursuit);
        }
        if (!update.m_bPursuitInCooldown && SoundAIView(pSoundAi).GetPursuitState() ==
            game::layout::SoundAiPursuitStateInactive)
        {
            SoundAIView(pSoundAi).SetPursuitState(game::layout::SoundAiPursuitStateActive);
        }
    }
    else
    {
        const bool bActiveChase = update.m_bTargetInSight && !update.m_bPursuitInCooldown && !update.m_bTargetBusted &&
                                  (SoundAIView(pSoundAi).GetFlags() & game::layout::SoundAiFlagBusted) == 0;
        if (bActiveChase && SoundAIView(pSoundAi).GetFocus() == game::layout::SoundAiFocusLost)
        {
            // SyncPursuit may run after the radio controller's one-shot
            // cooldown recovery and put the same pursuit back into kLost.
            // Repair that stale context immediately before MusicFlow consumes
            // it.  Do not touch terminal/busted outcomes or restart the score.
            SoundAIView(pSoundAi).SetFocus(game::layout::SoundAiFocusPursuit);
            result.m_bPursuitContextRestored = true;
        }
        if (bActiveChase && SoundAIView(pSoundAi).GetFocus() != game::layout::SoundAiFocusTerminal &&
            SoundAIView(pSoundAi).GetPursuitState() == game::layout::SoundAiPursuitStateInactive)
        {
            SoundAIView(pSoundAi).SetPursuitState(game::layout::SoundAiPursuitStateActive);
            result.m_bPursuitContextRestored = true;
        }
    }

    m_pPublishedSoundAi = pSoundAi;
    m_pPublishedPursuit = update.m_pPursuit;
    result.m_nState = SoundAIView(pSoundAi).GetPursuitState();
    result.m_nFocus = SoundAIView(pSoundAi).GetFocus();
    result.m_bPublished = true;
    result.m_bRaceOperation = update.m_bRaceOperation;
    StartInteractiveScore(result);
    PublishPursuitControl(update, result);
    return result;
}

SInteractiveMusicFlowUpdate CInteractiveMusicFlow::Release(native::IActivity* pSoundAiActivity)
{
    SInteractiveMusicFlowUpdate result{};
    native::SoundAI* pSoundAi = g_pGame->pSound->pSpeech->ResolvePrimary(pSoundAiActivity);
    if (!pSoundAi || pSoundAi != m_pPublishedSoundAi)
    {
        // SoundAI can detach before the music lease is released.
        m_bPursuitScoreOwned = false;
        StopInteractiveScore(result);
        Reset();
        return result;
    }

    result.m_bAttempted = true;
    result.m_pSoundAi = pSoundAi;
    result.m_pPursuit = m_pPublishedPursuit;

    result.m_nPreviousState = SoundAIView(pSoundAi).GetPursuitState();

    const auto nFlags = SoundAIView(pSoundAi).GetFlags();
    const auto nFocus = SoundAIView(pSoundAi).GetFocus();
    if (SoundAIView(pSoundAi).GetPursuit() == m_pPublishedPursuit && (nFlags & game::layout::SoundAiFlagBusted) == 0 &&
        nFocus != game::layout::SoundAiFocusTerminal)
    {
        SoundAIView(pSoundAi).SetPursuitState(game::layout::SoundAiPursuitStateInactive);
        result.m_bReleased = true;
    }
    result.m_nState = SoundAIView(pSoundAi).GetPursuitState();
    // Permit this intentional stop through the MusicFlow mode guard.  Native
    // stop/start calls made before Release while switching targets remain
    // blocked, but teardown must return control to the stock race/free-roam
    // music controller.
    m_bPursuitScoreOwned = false;
    StopInteractiveScore(result);
    Reset();
    return result;
}

bool CInteractiveMusicFlow::OverridePursuitControl(
    native::MusicFlow* pMusicFlow,
    const void* pMessage,
    void* pOutputMessage,
    std::size_t nOutputSize
) const
{
    (void)pMusicFlow;
    (void)pMessage;
    (void)pOutputMessage;
    (void)nOutputSize;
    return false;
}

bool CInteractiveMusicFlow::ShouldHoldInteractiveScore(native::MusicFlow* pMusicFlow) const
{
    // The closed-race music controller does not know that PlayerCar is the
    // pursuing police unit.  It may consequently stop the pursuit bank or
    // start licensed race music during a target hand-off.  Hold only the
    // exact MusicFlow instance that this active pursuit already owns; Release
    // clears ownership before making its intentional native stop call.
    return m_bPursuitScoreOwned && m_pPublishedSoundAi && m_pPublishedPursuit && pMusicFlow == m_pMusicFlow &&
           IsSupportedMusicFlow(pMusicFlow) && MusicFlowView(pMusicFlow).GetMode() ==
           game::layout::MusicFlowModeInteractive;
}

void CInteractiveMusicFlow::Reset()
{
    m_pPublishedSoundAi = nullptr;
    m_pPublishedPursuit = nullptr;
    ResetRaceFallback();
    ReleasePursuitAudioGate();
    m_nLastRequestedControl = -1;
    m_bPursuitScoreOwned = false;
    m_bPreviousRaceWorld = false;
    m_bScoreRestartPending = false;
}

native::MusicFlow* CInteractiveMusicFlow::ResolveMusicFlow()
{
    if (IsSupportedMusicFlow(m_pMusicFlow))
    {
        return m_pMusicFlow;
    }
    m_pMusicFlow = nullptr;

    const DWORD now = GetTickCount();
    if (m_dwNextMusicFlowDiscoverySweep != 0 && static_cast<LONG>(m_dwNextMusicFlowDiscoverySweep - now) > 0)
    {
        return nullptr;
    }

    const auto expectedVtable = GameMemory::Rebase(game::address::vtable::MusicFlow);
    std::uintptr_t cursor = m_nMusicFlowDiscoveryCursor >= MusicFlow::MusicFlowHeapScanBegin &&
                            m_nMusicFlowDiscoveryCursor < MusicFlow::MusicFlowHeapScanEnd
                                ? m_nMusicFlowDiscoveryCursor
                                : MusicFlow::MusicFlowHeapScanBegin;
    std::size_t bytesScanned = 0;
    while (cursor < MusicFlow::MusicFlowHeapScanEnd && bytesScanned < kMusicFlowDiscoveryBudget)
    {
        MEMORY_BASIC_INFORMATION region{};
        if (!VirtualQuery(reinterpret_cast<const void*>(cursor), &region, sizeof(region)))
        {
            break;
        }

        const std::uintptr_t regionBegin = reinterpret_cast<std::uintptr_t>(region.BaseAddress);
        const std::uintptr_t regionEnd = regionBegin + static_cast<std::uintptr_t>(region.RegionSize);
        if (IsReadableRegion(region) && region.Type == MEM_PRIVATE)
        {
            const std::uintptr_t scanBegin = AlignUpToPointer(std::max(cursor, regionBegin));
            std::uintptr_t address = scanBegin;
            const std::uintptr_t scanEnd = std::min(regionEnd, MusicFlow::MusicFlowHeapScanEnd);
            const std::uintptr_t budgetEnd = std::min(scanEnd, address + (kMusicFlowDiscoveryBudget - bytesScanned));
            const std::uintptr_t alignedBudgetEnd = AlignDownToPointer(budgetEnd);
            for (; address + sizeof(void*) <= alignedBudgetEnd; address += alignof(void*))
            {
                if (*reinterpret_cast<const std::uintptr_t*>(address) != expectedVtable)
                {
                    continue;
                }

                auto* candidate = reinterpret_cast<native::MusicFlow*>(address);
                if (IsSupportedMusicFlow(candidate))
                {
                    m_pMusicFlow = candidate;
                    m_nMusicFlowDiscoveryCursor = 0;
                    m_dwNextMusicFlowDiscoverySweep = 0;
                    return m_pMusicFlow;
                }
            }
            bytesScanned += alignedBudgetEnd - scanBegin;
            if (alignedBudgetEnd < scanEnd)
            {
                m_nMusicFlowDiscoveryCursor = alignedBudgetEnd;
                return nullptr;
            }
        }

        if (regionEnd <= cursor)
        {
            break;
        }
        cursor = regionEnd;
    }
    m_nMusicFlowDiscoveryCursor = cursor;
    if (cursor >= MusicFlow::MusicFlowHeapScanEnd)
    {
        m_nMusicFlowDiscoveryCursor = MusicFlow::MusicFlowHeapScanBegin;
        m_dwNextMusicFlowDiscoverySweep = now + kMusicFlowDiscoverySweepIntervalMs;
    }
    return nullptr;
}

bool CInteractiveMusicFlow::IsSupportedMusicFlow(native::MusicFlow* object) const
{
    return MusicFlowView(object).IsValid();
}

void CInteractiveMusicFlow::StartInteractiveScore(SInteractiveMusicFlowUpdate& update)
{
    if (IsAudioPaused())
    {
        return;
    }

    native::MusicFlow* musicFlow = ResolveMusicFlow();
    update.m_pMusicFlow = musicFlow;
    if (!musicFlow)
    {
        return;
    }
    if (m_bScoreRestartPending)
    {
        if (!MatchesNativeCode(
            game::address::function::MusicFlowTryStartPursuitMusic,
            profile::kExpectedMusicFlowTryStartPursuitPrologue
        ))
        {
            return;
        }
        // Use the validated native stop, then the full start helper below.
        // Restart on a confirmed world hand-off, never merely because
        // a stem temporarily exposes a non-playing slot. The pending flag is
        // cleared only after a successful start below.
        m_bPursuitScoreOwned = false;
        StopInteractiveScore(update);
        if (MusicFlowView(musicFlow).GetMode() == game::layout::MusicFlowModeInteractive)
        {
            return;
        }
        ResetRaceFallback();
    }
    // TryStartPursuitMusic rejects unless AudioManager's pursuit-score
    // reference is positive (speed.exe 0x4E750C). The player-as-cop path
    // never receives the stock local-perpetrator lease, including free roam.
    if (!AcquirePursuitAudioGate(update))
    {
        return;
    }

    const MusicFlowView flow(musicFlow);
    update.m_nPreviousMusicMode = flow.GetMode();
    update.m_nMusicSlotState = GetCurrentSlotState(musicFlow);
    update.m_bMusicAudible = IsAudibleSlotState(update.m_nMusicSlotState);
    const auto currentEvent = MusicFlowView(musicFlow).GetCurrentEvent();
    update.m_nCurrentMusicEvent = currentEvent;
    const bool pursuitEventNamed = currentEvent == MusicFlow::DefaultPursuitMusicEvent;
    const bool pursuitEventStarting = update.m_bRaceOperation && m_pRaceFallbackPursuit == update.m_pPursuit &&
                                      m_dwRaceFallbackStartedAt != 0 && currentEvent == 0;
    const bool pursuitEventOwned = pursuitEventNamed || pursuitEventStarting;

    // Ownership is an operation-level fact, not a slot-state observation.
    // MusicFlow legitimately exposes an empty/non-playing slot while changing
    // stems. Treating that transient state as a failed start restarted the
    // interactive bank and made the score sound as if it was stuck in place.
    if (m_bPursuitScoreOwned && flow.GetMode() == game::layout::MusicFlowModeInteractive)
    {
        update.m_nMusicMode = flow.GetMode();
        update.m_bMusicStarted = true;
        return;
    }

    // Once the race build has proved that its interactive bank is not
    // available, do not enter the mode-1 timeout path again.  The licensed
    // race flow may briefly publish mode 1 while changing slots; previously
    // that transient value caused RestoreRaceScore to run every frame and
    // continuously restarted (or silenced) the soundtrack.
    if (update.m_bRaceOperation && m_bRaceFallbackUnavailable && m_pRaceFallbackPursuit == update.m_pPursuit)
    {
        ReleasePursuitAudioGate(&update);
        update.m_nMusicMode = flow.GetMode();
        update.m_nRestoredRaceEvent = m_nRaceMusicEvent;
        return;
    }

    // Closed races can already own a mode-1 MusicFlow with their race event.
    // Mode alone therefore does not prove that the pursuit bank is active.
    // The old branch returned here and sent pursuit control into the race
    // event, where the value changed in memory but no chase stems existed.
    if (flow.GetMode() == game::layout::MusicFlowModeInteractive && (!update.m_bRaceOperation || pursuitEventOwned))
    {
        m_bPursuitScoreOwned = true;
        m_bRaceInteractiveConfirmed = true;
        update.m_nMusicMode = flow.GetMode();
        update.m_bMusicStarted = true;
        return;
    }

    if (!MatchesNativeCode(
        game::address::function::MusicFlowTryStartPursuitMusic,
        profile::kExpectedMusicFlowTryStartPursuitPrologue
    ))
    {
        return;
    }

    if (update.m_bRaceOperation && m_pRaceFallbackPursuit != update.m_pPursuit)
    {
        ResetRaceFallback();
        m_pRaceFallbackPursuit = update.m_pPursuit;
        const auto currentEvent = MusicFlowView(musicFlow).GetCurrentEvent();
        const auto previousEvent = MusicFlowView(musicFlow).GetPreviousEvent();
        m_nRaceMusicEvent = currentEvent != 0 && currentEvent != static_cast<std::uint32_t>(-1)
                                ? currentEvent
                                : previousEvent;
    }

    update.m_bMusicStartAttempted = true;
    bool accepted = MusicFlowView(musicFlow).TryStartPursuitMusic();

    // The stock helper intentionally refuses while a closed race owns its
    // normal soundtrack. Police arrest races are the one supported exception:
    // clear the old race event exactly as the helper does, then enter the same
    // MusicFlow virtual used by free-roam pursuits. This preserves the stock
    // interactive stems instead of layering another audio channel.
    if (!accepted && update.m_bRaceOperation && MatchesNativeCode(
            game::address::function::MusicFlowStartInteractive,
            profile::kExpectedMusicFlowStartInteractivePrologue
        ))
    {
        update.m_bRaceMusicFallback = true;
        MusicFlowView(musicFlow).ClearCurrentEvent();
        MusicFlowView(musicFlow).StartInteractive(MusicFlow::DefaultPursuitMusicEvent);
        m_dwRaceFallbackStartedAt = GetTickCount();
        accepted = flow.GetMode() == game::layout::MusicFlowModeInteractive;
    }
    if (accepted && update.m_bRaceOperation && flow.GetMode() == game::layout::MusicFlowModeInteractive &&
        m_dwRaceFallbackStartedAt == 0)
    {
        m_dwRaceFallbackStartedAt = GetTickCount();
    }
    if (accepted && flow.GetMode() == game::layout::MusicFlowModeInteractive)
    {
        m_bPursuitScoreOwned = true;
        m_bScoreRestartPending = false;
    }
    update.m_nMusicMode = flow.GetMode();
    update.m_nMusicSlotState = GetCurrentSlotState(musicFlow);
    update.m_bMusicAudible = IsAudibleSlotState(update.m_nMusicSlotState);
    update.m_nCurrentMusicEvent = MusicFlowView(musicFlow).GetCurrentEvent();
    update.m_bMusicStarted = accepted && flow.GetMode() == game::layout::MusicFlowModeInteractive;
}

void CInteractiveMusicFlow::StopInteractiveScore(SInteractiveMusicFlowUpdate& update)
{
    native::MusicFlow* musicFlow = ResolveMusicFlow();
    update.m_pMusicFlow = musicFlow;
    if (!musicFlow)
    {
        return;
    }

    const MusicFlowView flow(musicFlow);
    update.m_nPreviousMusicMode = flow.GetMode();
    auto stopInteractive = m_pStopInteractiveOriginal;
    if (!stopInteractive && MatchesNativeCode(
            game::address::function::MusicFlowStopInteractive,
            profile::kExpectedMusicFlowStopInteractivePrologue
        ))
    {
        stopInteractive = reinterpret_cast<StopInteractiveMusicFn>(GameMemory::Rebase(
            game::address::function::MusicFlowStopInteractive
        ));
    }
    if (flow.GetMode() != game::layout::MusicFlowModeInteractive || !stopInteractive)
    {
        update.m_nMusicMode = flow.GetMode();
        ReleasePursuitAudioGate(&update);
        return;
    }

    MusicFlowView(musicFlow).StopInteractive(stopInteractive);
    update.m_nMusicMode = flow.GetMode();
    update.m_bMusicStopped = flow.GetMode() == game::layout::MusicFlowModeStopped;
    ReleasePursuitAudioGate(&update);
}

void CInteractiveMusicFlow::PublishPursuitControl(
    const contracts::PursuitMusicRequest& source,
    SInteractiveMusicFlowUpdate& update
)
{
    (void)source;
    if (!update.m_pMusicFlow || update.m_nMusicMode != game::layout::MusicFlowModeInteractive || IsAudioPaused())
    {
        return;
    }

    const auto currentControl = MusicFlowView(update.m_pMusicFlow).GetControl();
    const auto previousControl = MusicFlowView(update.m_pMusicFlow).GetPreviousControl();
    update.m_nPreviousControl = previousControl;
    update.m_nAppliedControl = currentControl;
    update.m_nControl = currentControl;
    update.m_bControlPublished = false;
    update.m_bControlWasOverridden = false;

    // MusicFlow's stock pursuit producer at 0x71F4A0 is the sole authority
    // for this value. The police-player integration repairs its SoundAI and
    // AIPursuit inputs; publishing a second hand-authored control here made
    // native and plugin values alternate and could stall the interactive stem.
    m_nLastRequestedControl = -1;
}

int CInteractiveMusicFlow::GetCurrentSlotState(native::MusicFlow* object) const
{
    return MusicFlowView(object).GetCurrentSlotState();
}

bool CInteractiveMusicFlow::IsAudibleSlotState(int nState) const
{
    return nState == game::layout::MusicFlowSlotPlaying || nState == game::layout::MusicFlowSlotFading || nState ==
           game::layout::MusicFlowSlotCrossfading;
}

void CInteractiveMusicFlow::RestoreRaceScore(SInteractiveMusicFlowUpdate& update)
{
    native::MusicFlow* musicFlow = update.m_pMusicFlow;
    if (!musicFlow)
    {
        return;
    }

    if (MatchesNativeCode(
        game::address::function::MusicFlowStopInteractive,
        profile::kExpectedMusicFlowStopInteractivePrologue
    ))
    {
        const auto stopInteractive = reinterpret_cast<StopInteractiveMusicFn>(GameMemory::Rebase(
            game::address::function::MusicFlowStopInteractive
        ));
        MusicFlowView(musicFlow).StopInteractive(stopInteractive);
    }

    const bool hasRaceEvent = m_nRaceMusicEvent != 0 && m_nRaceMusicEvent != static_cast<std::uint32_t>(-1);
    if (hasRaceEvent && MatchesNativeCode(
            game::address::function::MusicFlowStartLicensed,
            profile::kExpectedMusicFlowStartLicensedPrologue
        ))
    {
        update.m_bRaceMusicRestored = MusicFlowView(musicFlow).StartLicensed(m_nRaceMusicEvent);
        if (update.m_bRaceMusicRestored)
        {
            update.m_nRestoredRaceEvent = m_nRaceMusicEvent;
        }
    }

    m_bRaceFallbackUnavailable = true;
    ReleasePursuitAudioGate(&update);
    update.m_nMusicMode = MusicFlowView(musicFlow).GetMode();
    update.m_nMusicSlotState = GetCurrentSlotState(musicFlow);
    update.m_bMusicAudible = IsAudibleSlotState(update.m_nMusicSlotState);
    update.m_bMusicStarted = false;
}

void CInteractiveMusicFlow::ResetRaceFallback()
{
    m_pRaceFallbackPursuit = nullptr;
    m_nRaceMusicEvent = 0;
    m_dwRaceFallbackStartedAt = 0;
    m_bRaceFallbackUnavailable = false;
    m_bRaceInteractiveConfirmed = false;
}

bool CInteractiveMusicFlow::AcquirePursuitAudioGate(SInteractiveMusicFlowUpdate& update)
{
    auto* manager = game::AudioManager::Get();
    const auto context = manager ? manager->GetMusicContext() : MusicContextView{};
    if (m_pPursuitAudioContext && m_pPursuitAudioContext != context.GetIdentity())
    {
        // The old owner is gone. Never restore through a stale field pointer.
        m_pPursuitAudioContext = nullptr;
        m_nPursuitAudioGatePrevious = 0;
    }
    int references = 0;
    if (!context.ReadPursuitReferences(references))
    {
        m_pPursuitAudioContext = nullptr;
        m_nPursuitAudioGatePrevious = 0;
        return false;
    }
    if (m_pPursuitAudioContext)
    {
        if (references == 0)
        {
            if (!context.SetPursuitReferences(1))
            {
                return false;
            }
            references = 1;
        }
        update.m_bAudioGateHeld = references > 0;
        return update.m_bAudioGateHeld;
    }
    if (references > 0)
    {
        update.m_bAudioGateHeld = true;
        return true;
    }
    if (references != 0 || !context.SetPursuitReferences(1))
    {
        return false;
    }
    m_pPursuitAudioContext = context.GetIdentity();
    m_nPursuitAudioGatePrevious = references;
    update.m_bAudioGateAcquired = true;
    update.m_bAudioGateHeld = true;
    return true;
}

void CInteractiveMusicFlow::ReleasePursuitAudioGate(SInteractiveMusicFlowUpdate* update)
{
    if (!m_pPursuitAudioContext)
    {
        return;
    }
    auto* manager = game::AudioManager::Get();
    const auto context = manager ? manager->GetMusicContext() : MusicContextView{};
    int references = 0;
    if (context.GetIdentity() == m_pPursuitAudioContext && context.ReadPursuitReferences(references) && references == 1
        && context.SetPursuitReferences(m_nPursuitAudioGatePrevious))
    {
        if (update)
        {
            update->m_bAudioGateReleased = true;
        }
    }
    m_pPursuitAudioContext = nullptr;
    m_nPursuitAudioGatePrevious = 0;
}
} // namespace cpa::nfs
