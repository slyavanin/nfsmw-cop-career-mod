#include "platform/sdk.hpp"
#include <NFSMODSDK/Game.MW05/Audio/AudioManager.h>
#include <NFSMODSDK/Game.MW05/Audio/SpeechObjects.h>
#include <NFSMODSDK/Game.MW05/Audio/MusicFlowAbi.h>
#include "audio/music/interactive_music.hpp"
#include <NFSMODSDK/Game.MW05/Audio/MusicFlow.h>
#include "game/game.hpp"
#include <NFSMODSDK/Game.MW05/VirtualSlots.h>
#include "platform/platform_constants.hpp"

#include <windows.h>

#include <algorithm>
#include <cstdint>
#include <cstring>

#include <NFSMODSDK/Game.MW05/ExecutableProfile.h>
#include <NFSMODSDK/Game.MW05/MW05.h>
#include <NFSMODSDK/Game.MW05/Pursuit/Pursuit.h>

namespace cpa::nfs
{
namespace
{
using MusicFlowProfile = mw05::abi::MusicFlow;
using StopInteractiveMusicFn = void(NFSMOD_THISCALL*)(native::MusicFlow*);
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
        mw05::address::global::SoundControlFlags
    ));
    return GameMemory::IsReadable(flags, sizeof(*flags)) && (*flags & mw05::sound_control_flag::PauseMenu) != 0;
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
        // no write. This leaves MusicFlowProfile free to play its native Busted or
        // Evaded transition without resurrecting the completed pursuit.
        return result;
    }

    native::SoundAI* pSoundAi = g_pGame->pSound->pSpeech->ResolvePrimary(pSoundAiActivity);
    const SoundAI soundView(pSoundAi);
    // Rebind SoundAI below without restarting the score when cycling racers
    // in the same world. Only a race exit replaces the native score context.
    if (m_bPreviousRaceWorld && !update.m_bRaceWorld)
    {
        m_bScoreRestartPending = true;
    }
    m_bPreviousRaceWorld = update.m_bRaceWorld;
    if (!pSoundAi || !IPursuit(update.m_pPursuit).IsValid())
    {
        return result;
    }

    result.m_bAttempted = true;
    result.m_pSoundAi = pSoundAi;
    result.m_pPursuit = update.m_pPursuit;

    native::IPursuit* pAiPursuit = soundView.GetAiPursuit();
    if (soundView.GetPursuit() != update.m_pPursuit && pAiPursuit != update.m_pPursuit)
    {
        // SoundAI must first accept the AI-racer pursuit through its native
        // activity. Never manufacture a pointer that its SyncPursuit pass has
        // not observed.
        return result;
    }

    const bool bNewPursuit = update.m_bRebind || m_pPublishedPursuit != update.m_pPursuit;

    result.m_nPreviousState = soundView.GetPursuitState();
    result.m_nPreviousFocus = soundView.GetFocus();

    soundView.SetPursuit(update.m_pPursuit);
    if (bNewPursuit)
    {
        soundView.SetFlags(soundView.GetFlags() & (~mw05::layout::SoundAiFlagBusted));
        // A rebind can select a racer already in cooldown. Keep the native
        // search phase; its producer owns both intensity and stem transitions.
        if (!update.m_bPursuitInCooldown)
        {
            soundView.SetFocus(mw05::layout::SoundAiFocusPursuit);
        }
        if (!update.m_bPursuitInCooldown && soundView.GetPursuitState() == mw05::layout::SoundAiPursuitStateInactive)
        {
            soundView.SetPursuitState(mw05::layout::SoundAiPursuitStateActive);
        }
    }
    else
    {
        const bool bActiveChase = update.m_bTargetInSight && !update.m_bPursuitInCooldown && !update.m_bTargetBusted
            && (soundView.GetFlags() & mw05::layout::SoundAiFlagBusted) == 0;
        if (bActiveChase && soundView.GetFocus() == mw05::layout::SoundAiFocusLost)
        {
            // SyncPursuit may run after the radio controller's one-shot
            // cooldown recovery and put the same pursuit back into kLost.
            // Repair that stale context immediately before MusicFlowProfile consumes
            // it.  Do not touch terminal/busted outcomes or restart the score.
            soundView.SetFocus(mw05::layout::SoundAiFocusPursuit);
            result.m_bPursuitContextRestored = true;
        }
        if (bActiveChase && soundView.GetFocus() != mw05::layout::SoundAiFocusTerminal
            && soundView.GetPursuitState() == mw05::layout::SoundAiPursuitStateInactive)
        {
            soundView.SetPursuitState(mw05::layout::SoundAiPursuitStateActive);
            result.m_bPursuitContextRestored = true;
        }
    }

    m_pPublishedSoundAi = pSoundAi;
    m_pPublishedPursuit = update.m_pPursuit;
    result.m_nState = soundView.GetPursuitState();
    result.m_nFocus = soundView.GetFocus();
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
    const SoundAI soundView(pSoundAi);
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

    result.m_nPreviousState = soundView.GetPursuitState();

    const auto nFlags = soundView.GetFlags();
    const auto nFocus = soundView.GetFocus();
    if (soundView.GetPursuit() == m_pPublishedPursuit && (nFlags & mw05::layout::SoundAiFlagBusted) == 0
        && nFocus != mw05::layout::SoundAiFocusTerminal)
    {
        soundView.SetPursuitState(mw05::layout::SoundAiPursuitStateInactive);
        result.m_bReleased = true;
    }
    result.m_nState = soundView.GetPursuitState();
    // Permit this intentional stop through the MusicFlowProfile mode guard.  Native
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
    // exact MusicFlowProfile instance that this active pursuit already owns; Release
    // clears ownership before making its intentional native stop call.
    return m_bPursuitScoreOwned && m_pPublishedSoundAi && m_pPublishedPursuit && pMusicFlow == m_pMusicFlow &&
           IsSupportedMusicFlow(pMusicFlow) && MusicFlow(pMusicFlow).GetMode() ==
           mw05::layout::MusicFlowModeInteractive;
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

    const auto expectedVtable = GameMemory::Rebase(mw05::address::vtable::MusicFlow);
    std::uintptr_t cursor = m_nMusicFlowDiscoveryCursor >= MusicFlowProfile::MusicFlowHeapScanBegin &&
                            m_nMusicFlowDiscoveryCursor < MusicFlowProfile::MusicFlowHeapScanEnd
                                ? m_nMusicFlowDiscoveryCursor
                                : MusicFlowProfile::MusicFlowHeapScanBegin;
    std::size_t bytesScanned = 0;
    while (cursor < MusicFlowProfile::MusicFlowHeapScanEnd && bytesScanned < kMusicFlowDiscoveryBudget)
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
            const std::uintptr_t scanEnd = std::min(regionEnd, MusicFlowProfile::MusicFlowHeapScanEnd);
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
    if (cursor >= MusicFlowProfile::MusicFlowHeapScanEnd)
    {
        m_nMusicFlowDiscoveryCursor = MusicFlowProfile::MusicFlowHeapScanBegin;
        m_dwNextMusicFlowDiscoverySweep = now + kMusicFlowDiscoverySweepIntervalMs;
    }
    return nullptr;
}

bool CInteractiveMusicFlow::IsSupportedMusicFlow(native::MusicFlow* object) const
{
    return MusicFlow(object).IsValid();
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
            mw05::address::function::MusicFlowTryStartPursuitMusic,
            mw05::profile::kExpectedMusicFlowTryStartPursuitPrologue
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
        if (MusicFlow(musicFlow).GetMode() == mw05::layout::MusicFlowModeInteractive)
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

    const MusicFlow flow(musicFlow);
    update.m_nPreviousMusicMode = flow.GetMode();
    update.m_nMusicSlotState = GetCurrentSlotState(musicFlow);
    update.m_bMusicAudible = IsAudibleSlotState(update.m_nMusicSlotState);
    const auto currentEvent = flow.GetCurrentEvent();
    update.m_nCurrentMusicEvent = currentEvent;
    const bool pursuitEventNamed = currentEvent == MusicFlowProfile::DefaultPursuitMusicEvent;
    const bool pursuitEventStarting = update.m_bRaceOperation && m_pRaceFallbackPursuit == update.m_pPursuit &&
                                      m_dwRaceFallbackStartedAt != 0 && currentEvent == 0;
    const bool pursuitEventOwned = pursuitEventNamed || pursuitEventStarting;

    // Ownership is an operation-level fact, not a slot-state observation.
    // MusicFlowProfile legitimately exposes an empty/non-playing slot while changing
    // stems. Treating that transient state as a failed start restarted the
    // interactive bank and made the score sound as if it was stuck in place.
    if (m_bPursuitScoreOwned && flow.GetMode() == mw05::layout::MusicFlowModeInteractive)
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

    // Closed races can already own a mode-1 MusicFlowProfile with their race event.
    // Mode alone therefore does not prove that the pursuit bank is active.
    // The old branch returned here and sent pursuit control into the race
    // event, where the value changed in memory but no chase stems existed.
    if (flow.GetMode() == mw05::layout::MusicFlowModeInteractive && (!update.m_bRaceOperation || pursuitEventOwned))
    {
        m_bPursuitScoreOwned = true;
        m_bRaceInteractiveConfirmed = true;
        update.m_nMusicMode = flow.GetMode();
        update.m_bMusicStarted = true;
        return;
    }

    if (!MatchesNativeCode(
        mw05::address::function::MusicFlowTryStartPursuitMusic,
        mw05::profile::kExpectedMusicFlowTryStartPursuitPrologue
    ))
    {
        return;
    }

    if (update.m_bRaceOperation && m_pRaceFallbackPursuit != update.m_pPursuit)
    {
        ResetRaceFallback();
        m_pRaceFallbackPursuit = update.m_pPursuit;
        const auto currentEvent = flow.GetCurrentEvent();
        const auto previousEvent = flow.GetPreviousEvent();
        m_nRaceMusicEvent = currentEvent != 0 && currentEvent != static_cast<std::uint32_t>(-1)
                                ? currentEvent
                                : previousEvent;
    }

    update.m_bMusicStartAttempted = true;
    bool accepted = flow.TryStartPursuitMusic();

    // The stock helper intentionally refuses while a closed race owns its
    // normal soundtrack. Police arrest races are the one supported exception:
    // clear the old race event exactly as the helper does, then enter the same
    // MusicFlowProfile virtual used by free-roam pursuits. This preserves the stock
    // interactive stems instead of layering another audio channel.
    if (!accepted && update.m_bRaceOperation && MatchesNativeCode(
            mw05::address::function::MusicFlowStartInteractive,
            mw05::profile::kExpectedMusicFlowStartInteractivePrologue
        ))
    {
        update.m_bRaceMusicFallback = true;
        flow.ClearCurrentEvent();
        flow.StartInteractive(MusicFlowProfile::DefaultPursuitMusicEvent);
        m_dwRaceFallbackStartedAt = GetTickCount();
        accepted = flow.GetMode() == mw05::layout::MusicFlowModeInteractive;
    }
    if (accepted && update.m_bRaceOperation && flow.GetMode() == mw05::layout::MusicFlowModeInteractive &&
        m_dwRaceFallbackStartedAt == 0)
    {
        m_dwRaceFallbackStartedAt = GetTickCount();
    }
    if (accepted && flow.GetMode() == mw05::layout::MusicFlowModeInteractive)
    {
        m_bPursuitScoreOwned = true;
        m_bScoreRestartPending = false;
    }
    update.m_nMusicMode = flow.GetMode();
    update.m_nMusicSlotState = GetCurrentSlotState(musicFlow);
    update.m_bMusicAudible = IsAudibleSlotState(update.m_nMusicSlotState);
    update.m_nCurrentMusicEvent = flow.GetCurrentEvent();
    update.m_bMusicStarted = accepted && flow.GetMode() == mw05::layout::MusicFlowModeInteractive;
}

void CInteractiveMusicFlow::StopInteractiveScore(SInteractiveMusicFlowUpdate& update)
{
    native::MusicFlow* musicFlow = ResolveMusicFlow();
    update.m_pMusicFlow = musicFlow;
    if (!musicFlow)
    {
        return;
    }

    const MusicFlow flow(musicFlow);
    update.m_nPreviousMusicMode = flow.GetMode();
    auto stopInteractive = m_pStopInteractiveOriginal;
    if (!stopInteractive && MatchesNativeCode(
            mw05::address::function::MusicFlowStopInteractive,
            mw05::profile::kExpectedMusicFlowStopInteractivePrologue
        ))
    {
        stopInteractive = reinterpret_cast<StopInteractiveMusicFn>(GameMemory::Rebase(
            mw05::address::function::MusicFlowStopInteractive
        ));
    }
    if (flow.GetMode() != mw05::layout::MusicFlowModeInteractive || !stopInteractive)
    {
        update.m_nMusicMode = flow.GetMode();
        ReleasePursuitAudioGate(&update);
        return;
    }

    MusicFlow(musicFlow).StopInteractive(stopInteractive);
    update.m_nMusicMode = flow.GetMode();
    update.m_bMusicStopped = flow.GetMode() == mw05::layout::MusicFlowModeStopped;
    ReleasePursuitAudioGate(&update);
}

void CInteractiveMusicFlow::PublishPursuitControl(
    const contracts::PursuitMusicRequest& source,
    SInteractiveMusicFlowUpdate& update
)
{
    (void)source;
    if (!update.m_pMusicFlow || update.m_nMusicMode != mw05::layout::MusicFlowModeInteractive || IsAudioPaused())
    {
        return;
    }

    const auto currentControl = MusicFlow(update.m_pMusicFlow).GetControl();
    const auto previousControl = MusicFlow(update.m_pMusicFlow).GetPreviousControl();
    update.m_nPreviousControl = previousControl;
    update.m_nAppliedControl = currentControl;
    update.m_nControl = currentControl;
    update.m_bControlPublished = false;
    update.m_bControlWasOverridden = false;

    // MusicFlowProfile's stock pursuit producer at 0x71F4A0 is the sole authority
    // for this value. The police-player integration repairs its SoundAI and
    // AIPursuit inputs; publishing a second hand-authored control here made
    // native and plugin values alternate and could stall the interactive stem.
    m_nLastRequestedControl = -1;
}

int CInteractiveMusicFlow::GetCurrentSlotState(native::MusicFlow* object) const
{
    return MusicFlow(object).GetCurrentSlotState();
}

bool CInteractiveMusicFlow::IsAudibleSlotState(int nState) const
{
    return nState == mw05::layout::MusicFlowSlotPlaying || nState == mw05::layout::MusicFlowSlotFading || nState ==
           mw05::layout::MusicFlowSlotCrossfading;
}

void CInteractiveMusicFlow::RestoreRaceScore(SInteractiveMusicFlowUpdate& update)
{
    native::MusicFlow* musicFlow = update.m_pMusicFlow;
    if (!musicFlow)
    {
        return;
    }

    const auto flow = MusicFlow(musicFlow);
    if (MatchesNativeCode(
        mw05::address::function::MusicFlowStopInteractive,
        mw05::profile::kExpectedMusicFlowStopInteractivePrologue
    ))
    {
        const auto stopInteractive = reinterpret_cast<StopInteractiveMusicFn>(GameMemory::Rebase(
            mw05::address::function::MusicFlowStopInteractive
        ));
        flow.StopInteractive(stopInteractive);
    }

    const bool hasRaceEvent = m_nRaceMusicEvent != 0 && m_nRaceMusicEvent != static_cast<std::uint32_t>(-1);
    if (hasRaceEvent && MatchesNativeCode(
            mw05::address::function::MusicFlowStartLicensed,
            mw05::profile::kExpectedMusicFlowStartLicensedPrologue
        ))
    {
        update.m_bRaceMusicRestored = flow.StartLicensed(m_nRaceMusicEvent);
        if (update.m_bRaceMusicRestored)
        {
            update.m_nRestoredRaceEvent = m_nRaceMusicEvent;
        }
    }

    m_bRaceFallbackUnavailable = true;
    ReleasePursuitAudioGate(&update);
    update.m_nMusicMode = flow.GetMode();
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
    auto* manager = mw05::AudioManager::Get();
    const auto context = manager ? manager->GetMusicContext() : MusicContext{};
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
    auto* manager = mw05::AudioManager::Get();
    const auto context = manager ? manager->GetMusicContext() : MusicContext{};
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
