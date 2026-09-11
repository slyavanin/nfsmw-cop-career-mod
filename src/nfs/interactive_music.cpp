#include "nfs/interactive_music.hpp"
#include "nfs/mw05/virtual_slots.hpp"
#include "core/constants/platform_constants.hpp"

#include <windows.h>

#include <algorithm>
#include <cstdint>
#include <cstring>

#include "core/calling_conventions.hpp"
#include "core/game_memory.hpp"
#include "nfs/mw05/executable_profile.hpp"
#include "nfs/mw05/native.hpp"
#include "nfs/pursuit.hpp"

namespace cpa::nfs
{
namespace
{

using TryStartPursuitMusicFn =
    bool(CPA_THISCALL*)(void*);
using StartInteractiveMusicFn =
    void(CPA_THISCALL*)(void*, std::uint32_t);
using StartLicensedMusicFn =
    void(CPA_THISCALL*)(void*, std::uint32_t);
using StopInteractiveMusicFn =
    void(CPA_THISCALL*)(void*);
constexpr std::uintptr_t kMusicFlowHeapScanBegin =
    0x01000000u;
constexpr std::uintptr_t kMusicFlowHeapScanEnd =
    0x10000000u;
constexpr std::size_t kMusicFlowDiscoveryBudget =
    1024u * 1024u;
constexpr DWORD kMusicFlowDiscoverySweepIntervalMs = 1000u;
constexpr std::uint32_t kDefaultPursuitMusicEvent =
    0x016E7282u;
bool IsReadableRegion(const MEMORY_BASIC_INFORMATION& region)
{
    if (region.State != MEM_COMMIT ||
        (region.Protect & PAGE_GUARD) != 0 ||
        (region.Protect & PAGE_NOACCESS) != 0)
    {
        return false;
    }

    const DWORD protection = region.Protect & cpa::platform::PageProtectionMask;
    return protection == PAGE_READONLY ||
        protection == PAGE_READWRITE ||
        protection == PAGE_WRITECOPY ||
        protection == PAGE_EXECUTE_READ ||
        protection == PAGE_EXECUTE_READWRITE ||
        protection == PAGE_EXECUTE_WRITECOPY;
}

template <std::size_t Size>
bool MatchesNativeCode(
    std::uintptr_t preferredAddress,
    const std::uint8_t (&expected)[Size])
{
    const auto address = reinterpret_cast<const void*>(
        GameMemory::Rebase(preferredAddress));
    return GameMemory::IsReadable(address, Size) &&
        std::memcmp(address, expected, Size) == 0;
}

bool IsAudioPaused()
{
    const auto* flags =
        reinterpret_cast<const std::uint32_t*>(
            GameMemory::Rebase(
                game::address::global::SoundControlFlags));
    return GameMemory::IsReadable(flags, sizeof(*flags)) &&
        (*flags & game::sound_control_flag::PauseMenu) != 0;
}

} // namespace

void CInteractiveMusicFlow::SetStopInteractiveOriginal(
    StopInteractiveMusicFn original)
{
    // Supplied only after the hook installer validates the native prologue
    // and installs its trampoline. Keep it across pursuit/session resets.
    m_pStopInteractiveOriginal = original;
}

SInteractiveMusicFlowUpdate CInteractiveMusicFlow::Synchronize(
    void* pSoundAiActivity,
    const contracts::PursuitMusicRequest& update)
{
    if (update.m_bRelease)
    {
        return Release(pSoundAiActivity);
    }

    SInteractiveMusicFlowUpdate result{};
    if (!update.m_bPublish ||
        !update.m_pPursuit)
    {
        // Maintaining the lease between race targets intentionally performs
        // no write. This leaves MusicFlow free to play its native Busted or
        // Evaded transition without resurrecting the completed pursuit.
        return result;
    }

    void* pSoundAi = m_soundAi.ResolvePrimary(pSoundAiActivity);
    // A completed target can leave a terminal music event in interactive
    // mode. Rebinding the pursuit must start a new score even when mode is 1.
    // Latch before checking SoundAI: a confirmed hand-off may need several
    // frames to reach its native context, or audio may currently be paused.
    if (update.m_bRebind ||
        (m_bPreviousRaceWorld && !update.m_bRaceWorld)) {
        m_bScoreRestartPending = true;
    }
    m_bPreviousRaceWorld = update.m_bRaceWorld;
    if (!pSoundAi ||
        !IPursuitView(update.m_pPursuit).IsValid())
    {
        return result;
    }

    result.m_bAttempted = true;
    result.m_pSoundAi = pSoundAi;
    result.m_pPursuit = update.m_pPursuit;

    auto& pPursuit = game::Field<void*>(
        pSoundAi, game::layout::SoundAiPursuit);
    void* pAiPursuit = game::Field<void*>(
        pSoundAi, game::layout::SoundAiAiPursuit);
    if (pPursuit != update.m_pPursuit &&
        pAiPursuit != update.m_pPursuit)
    {
        // SoundAI must first accept the AI-racer pursuit through its native
        // activity. Never manufacture a pointer that its SyncPursuit pass has
        // not observed.
        return result;
    }

    const bool bNewPursuit =
        update.m_bRebind || m_pPublishedPursuit != update.m_pPursuit;
    auto& nState = game::Field<int>(
        pSoundAi, game::layout::SoundAiPursuitState);
    auto& nFocus = game::Field<int>(
        pSoundAi, game::layout::SoundAiFocus);
    auto& nFlags = game::Field<std::uint32_t>(
        pSoundAi, game::layout::SoundAiFlags);
    result.m_nPreviousState = nState;
    result.m_nPreviousFocus = nFocus;

    pPursuit = update.m_pPursuit;
    if (bNewPursuit)
    {
        nFlags &= ~game::layout::SoundAiFlagBusted;
        nFocus = game::layout::SoundAiFocusPursuit;
        if (nState ==
            game::layout::SoundAiPursuitStateInactive)
        {
            nState =
                game::layout::SoundAiPursuitStateActive;
        }
    }
    else
    {
        const bool bActiveChase =
            update.m_bTargetInSight &&
            !update.m_bPursuitInCooldown &&
            !update.m_bTargetBusted &&
            (nFlags & game::layout::SoundAiFlagBusted) == 0;
        if (bActiveChase &&
            nFocus == game::layout::SoundAiFocusLost)
        {
            // SyncPursuit may run after the radio controller's one-shot
            // cooldown recovery and put the same pursuit back into kLost.
            // Repair that stale context immediately before MusicFlow consumes
            // it.  Do not touch terminal/busted outcomes or restart the score.
            nFocus = game::layout::SoundAiFocusPursuit;
            result.m_bPursuitContextRestored = true;
        }
        if (bActiveChase &&
            nFocus != game::layout::SoundAiFocusTerminal &&
            nState == game::layout::SoundAiPursuitStateInactive)
        {
            nState = game::layout::SoundAiPursuitStateActive;
            result.m_bPursuitContextRestored = true;
        }
    }

    m_pPublishedSoundAi = pSoundAi;
    m_pPublishedPursuit = update.m_pPursuit;
    result.m_nState = nState;
    result.m_nFocus = nFocus;
    result.m_bPublished = true;
    result.m_bRaceOperation =
        update.m_bRaceOperation;
    StartInteractiveScore(result);
    PublishPursuitControl(update, result);
    return result;
}

SInteractiveMusicFlowUpdate CInteractiveMusicFlow::Release(
    void* pSoundAiActivity)
{
    SInteractiveMusicFlowUpdate result{};
    void* pSoundAi = m_soundAi.ResolvePrimary(pSoundAiActivity);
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
    auto& nState = game::Field<int>(
        pSoundAi, game::layout::SoundAiPursuitState);
    result.m_nPreviousState = nState;

    const auto nFlags = game::Field<std::uint32_t>(
        pSoundAi, game::layout::SoundAiFlags);
    const auto nFocus = game::Field<int>(
        pSoundAi, game::layout::SoundAiFocus);
    if (game::Field<void*>(
            pSoundAi,
            game::layout::SoundAiPursuit) ==
            m_pPublishedPursuit &&
        (nFlags & game::layout::SoundAiFlagBusted) == 0 &&
        nFocus != game::layout::SoundAiFocusTerminal)
    {
        nState = game::layout::SoundAiPursuitStateInactive;
        result.m_bReleased = true;
    }
    result.m_nState = nState;
    // Permit this intentional stop through the MusicFlow mode guard.  Native
    // stop/start calls made before Release while switching targets remain
    // blocked, but teardown must return control to the stock race/free-roam
    // music controller.
    m_bPursuitScoreOwned = false;
    StopInteractiveScore(result);
    Reset();
    return result;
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

void CInteractiveMusicFlow::ResetRaceFallback()
{
    m_pRaceFallbackPursuit = nullptr;
    m_nRaceMusicEvent = 0;
    m_dwRaceFallbackStartedAt = 0;
    m_bRaceFallbackUnavailable = false;
    m_bRaceInteractiveConfirmed = false;
}

void CInteractiveMusicFlow::PublishPursuitControl(
    const contracts::PursuitMusicRequest& source,
    SInteractiveMusicFlowUpdate& update)
{
    (void)source;
    if (!update.m_pMusicFlow ||
        update.m_nMusicMode !=
            game::layout::MusicFlowModeInteractive ||
        IsAudioPaused())
    {
        return;
    }

    const auto currentControl = game::Field<std::int8_t>(
        update.m_pMusicFlow,
        game::layout::MusicFlowControl);
    const auto previousControl = game::Field<std::int8_t>(
        update.m_pMusicFlow,
        game::layout::MusicFlowPreviousControl);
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

bool CInteractiveMusicFlow::OverridePursuitControl(
    void* pMusicFlow, const void* pMessage,
    void* pOutputMessage, std::size_t nOutputSize) const
{
    (void)pMusicFlow;
    (void)pMessage;
    (void)pOutputMessage;
    (void)nOutputSize;
    return false;
}

bool CInteractiveMusicFlow::ShouldHoldInteractiveScore(
    void* pMusicFlow) const
{
    // The closed-race music controller does not know that PlayerCar is the
    // pursuing police unit.  It may consequently stop the pursuit bank or
    // start licensed race music during a target hand-off.  Hold only the
    // exact MusicFlow instance that this active pursuit already owns; Release
    // clears ownership before making its intentional native stop call.
    return m_bPursuitScoreOwned &&
        m_pPublishedSoundAi &&
        m_pPublishedPursuit &&
        pMusicFlow == m_pMusicFlow &&
        IsSupportedMusicFlow(pMusicFlow) &&
        game::Field<int>(
            pMusicFlow,
            game::layout::MusicFlowMode) ==
            game::layout::MusicFlowModeInteractive;
}

bool CInteractiveMusicFlow::IsSupportedMusicFlow(
    void* pMusicFlow) const
{
    if (!GameMemory::IsReadable(
            pMusicFlow,
            game::layout::MusicFlowMode +
                sizeof(std::uint32_t)))
    {
        return false;
    }

    auto** table = *reinterpret_cast<void***>(pMusicFlow);
    if (table != reinterpret_cast<void**>(
            GameMemory::Rebase(
                game::address::vtable::MusicFlow)) ||
        !GameMemory::IsReadable(
            table + game::slot::MusicFlowLastValidatedSlot, sizeof(void*)))
    {
        return false;
    }

    const int mode = game::Field<int>(
        pMusicFlow, game::layout::MusicFlowMode);
    const int track = game::Field<int>(
        pMusicFlow, game::layout::MusicFlowTrack);
    return mode >= game::layout::MusicFlowModeStopped &&
        mode <= game::layout::MusicFlowModeLicensed &&
        track >= 0 && track < game::music_flow::TrackCount &&
        table[game::slot::MusicFlowStartInteractive] == reinterpret_cast<void*>(
            GameMemory::Rebase(
                game::address::function::
                    MusicFlowStartInteractive));
}

void* CInteractiveMusicFlow::ResolveMusicFlow()
{
    if (IsSupportedMusicFlow(m_pMusicFlow))
    {
        return m_pMusicFlow;
    }
    m_pMusicFlow = nullptr;

    const DWORD now = GetTickCount();
    if (m_dwNextMusicFlowDiscoverySweep != 0 &&
        static_cast<LONG>(
            m_dwNextMusicFlowDiscoverySweep - now) > 0)
    {
        return nullptr;
    }

    const auto expectedVtable =
        GameMemory::Rebase(
            game::address::vtable::MusicFlow);
    std::uintptr_t cursor =
        m_nMusicFlowDiscoveryCursor >=
                kMusicFlowHeapScanBegin &&
            m_nMusicFlowDiscoveryCursor <
                kMusicFlowHeapScanEnd
            ? m_nMusicFlowDiscoveryCursor
            : kMusicFlowHeapScanBegin;
    std::size_t bytesScanned = 0;
    while (cursor < kMusicFlowHeapScanEnd &&
           bytesScanned < kMusicFlowDiscoveryBudget)
    {
        MEMORY_BASIC_INFORMATION region{};
        if (!VirtualQuery(
                reinterpret_cast<const void*>(cursor),
                &region, sizeof(region)))
        {
            break;
        }

        const std::uintptr_t regionBegin =
            reinterpret_cast<std::uintptr_t>(
                region.BaseAddress);
        const std::uintptr_t regionEnd =
            regionBegin +
            static_cast<std::uintptr_t>(
                region.RegionSize);
        if (IsReadableRegion(region) &&
            region.Type == MEM_PRIVATE)
        {
            std::uintptr_t address =
                (std::max(
                     cursor,
                     regionBegin) +
                 (alignof(void*) - 1)) &
                ~(static_cast<std::uintptr_t>(
                    alignof(void*) - 1));
            const std::uintptr_t scanEnd =
                std::min(
                    regionEnd,
                    kMusicFlowHeapScanEnd);
            const std::uintptr_t budgetEnd =
                std::min(
                    scanEnd,
                    address +
                        static_cast<std::uintptr_t>(
                            kMusicFlowDiscoveryBudget -
                            bytesScanned));
            const std::uintptr_t alignedBudgetEnd =
                budgetEnd &
                ~(static_cast<std::uintptr_t>(
                    alignof(void*) - 1));
            for (;
                 address + sizeof(void*) <=
                     alignedBudgetEnd;
                 address += alignof(void*))
            {
                if (*reinterpret_cast<
                        const std::uintptr_t*>(address) !=
                        expectedVtable)
                {
                    continue;
                }

                void* candidate =
                    reinterpret_cast<void*>(address);
                if (IsSupportedMusicFlow(candidate))
                {
                    m_pMusicFlow = candidate;
                    m_nMusicFlowDiscoveryCursor = 0;
                    m_dwNextMusicFlowDiscoverySweep = 0;
                    return m_pMusicFlow;
                }
            }
            bytesScanned += static_cast<std::size_t>(
                alignedBudgetEnd -
                ((std::max(
                      cursor,
                      regionBegin) +
                  (alignof(void*) - 1)) &
                 ~(static_cast<std::uintptr_t>(
                     alignof(void*) - 1))));
            if (alignedBudgetEnd < scanEnd)
            {
                m_nMusicFlowDiscoveryCursor =
                    alignedBudgetEnd;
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
    if (cursor >= kMusicFlowHeapScanEnd)
    {
        m_nMusicFlowDiscoveryCursor =
            kMusicFlowHeapScanBegin;
        m_dwNextMusicFlowDiscoverySweep =
            now + kMusicFlowDiscoverySweepIntervalMs;
    }
    return nullptr;
}

void CInteractiveMusicFlow::StartInteractiveScore(
    SInteractiveMusicFlowUpdate& update)
{
    if (IsAudioPaused())
    {
        return;
    }

    void* musicFlow = ResolveMusicFlow();
    update.m_pMusicFlow = musicFlow;
    if (!musicFlow)
    {
        return;
    }
    if (m_bScoreRestartPending) {
        if (!MatchesNativeCode(
                game::address::function::MusicFlowTryStartPursuitMusic,
                profile::kExpectedMusicFlowTryStartPursuitPrologue)) {
            return;
        }
        // Use the validated native stop, then the full start helper below.
        // Restart on a confirmed target/world hand-off, never merely because
        // a stem temporarily exposes a non-playing slot. The pending flag is
        // cleared only after a successful start below.
        m_bPursuitScoreOwned = false;
        StopInteractiveScore(update);
        if (game::Field<int>(musicFlow, game::layout::MusicFlowMode) ==
            game::layout::MusicFlowModeInteractive) {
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

    auto& mode = game::Field<int>(
        musicFlow, game::layout::MusicFlowMode);
    update.m_nPreviousMusicMode = mode;
    update.m_nMusicSlotState =
        GetCurrentSlotState(musicFlow);
    update.m_bMusicAudible =
        IsAudibleSlotState(
            update.m_nMusicSlotState);
    const auto currentEvent =
        game::Field<std::uint32_t>(
            musicFlow,
            game::layout::MusicFlowCurrentEvent);
    update.m_nCurrentMusicEvent = currentEvent;
    const bool pursuitEventNamed =
        currentEvent == kDefaultPursuitMusicEvent;
    const bool pursuitEventStarting =
        update.m_bRaceOperation &&
        m_pRaceFallbackPursuit == update.m_pPursuit &&
        m_dwRaceFallbackStartedAt != 0 &&
        currentEvent == 0;
    const bool pursuitEventOwned =
        pursuitEventNamed || pursuitEventStarting;

    // Ownership is an operation-level fact, not a slot-state observation.
    // MusicFlow legitimately exposes an empty/non-playing slot while changing
    // stems. Treating that transient state as a failed start restarted the
    // interactive bank and made the score sound as if it was stuck in place.
    if (m_bPursuitScoreOwned &&
        mode == game::layout::MusicFlowModeInteractive)
    {
        update.m_nMusicMode = mode;
        update.m_bMusicStarted = true;
        return;
    }

    // Once the race build has proved that its interactive bank is not
    // available, do not enter the mode-1 timeout path again.  The licensed
    // race flow may briefly publish mode 1 while changing slots; previously
    // that transient value caused RestoreRaceScore to run every frame and
    // continuously restarted (or silenced) the soundtrack.
    if (update.m_bRaceOperation &&
        m_bRaceFallbackUnavailable &&
        m_pRaceFallbackPursuit ==
            update.m_pPursuit)
    {
        ReleasePursuitAudioGate(&update);
        update.m_nMusicMode = mode;
        update.m_nRestoredRaceEvent =
            m_nRaceMusicEvent;
        return;
    }

    // Closed races can already own a mode-1 MusicFlow with their race event.
    // Mode alone therefore does not prove that the pursuit bank is active.
    // The old branch returned here and sent pursuit control into the race
    // event, where the value changed in memory but no chase stems existed.
    if (mode == game::layout::MusicFlowModeInteractive &&
        (!update.m_bRaceOperation ||
         pursuitEventOwned))
    {
        m_bPursuitScoreOwned = true;
        m_bRaceInteractiveConfirmed = true;
        update.m_nMusicMode = mode;
        update.m_bMusicStarted = true;
        return;
    }

    if (!MatchesNativeCode(
            game::address::function::
                MusicFlowTryStartPursuitMusic,
            profile::
                kExpectedMusicFlowTryStartPursuitPrologue))
    {
        return;
    }

    if (update.m_bRaceOperation &&
        m_pRaceFallbackPursuit != update.m_pPursuit)
    {
        ResetRaceFallback();
        m_pRaceFallbackPursuit = update.m_pPursuit;
        const auto currentEvent =
            game::Field<std::uint32_t>(
                musicFlow,
                game::layout::MusicFlowCurrentEvent);
        const auto previousEvent =
            game::Field<std::uint32_t>(
                musicFlow,
                game::layout::MusicFlowPreviousEvent);
        m_nRaceMusicEvent =
            currentEvent != 0 &&
            currentEvent !=
                static_cast<std::uint32_t>(-1)
                ? currentEvent
                : previousEvent;
    }

    update.m_bMusicStartAttempted = true;
    const auto tryStartPursuitMusic =
        reinterpret_cast<TryStartPursuitMusicFn>(
            GameMemory::Rebase(
                game::address::function::
                    MusicFlowTryStartPursuitMusic));
    bool accepted =
        tryStartPursuitMusic(musicFlow);

    // The stock helper intentionally refuses while a closed race owns its
    // normal soundtrack. Police arrest races are the one supported exception:
    // clear the old race event exactly as the helper does, then enter the same
    // MusicFlow virtual used by free-roam pursuits. This preserves the stock
    // interactive stems instead of layering another audio channel.
    if (!accepted &&
        update.m_bRaceOperation &&
        MatchesNativeCode(
            game::address::function::
                MusicFlowStartInteractive,
            profile::
                kExpectedMusicFlowStartInteractivePrologue))
    {
        update.m_bRaceMusicFallback = true;
        game::Field<std::uint32_t>(
            musicFlow,
            game::layout::MusicFlowCurrentEvent) = 0;
        const auto startInteractive =
            reinterpret_cast<StartInteractiveMusicFn>(
                GameMemory::Rebase(
                    game::address::function::
                        MusicFlowStartInteractive));
        startInteractive(
            musicFlow,
            kDefaultPursuitMusicEvent);
        m_dwRaceFallbackStartedAt =
            GetTickCount();
        accepted =
            mode ==
            game::layout::MusicFlowModeInteractive;
    }
    if (accepted &&
        update.m_bRaceOperation &&
        mode == game::layout::MusicFlowModeInteractive &&
        m_dwRaceFallbackStartedAt == 0)
    {
        m_dwRaceFallbackStartedAt =
            GetTickCount();
    }
    if (accepted &&
        mode == game::layout::MusicFlowModeInteractive)
    {
        m_bPursuitScoreOwned = true;
        m_bScoreRestartPending = false;
    }
    update.m_nMusicMode = mode;
    update.m_nMusicSlotState =
        GetCurrentSlotState(musicFlow);
    update.m_bMusicAudible =
        IsAudibleSlotState(
            update.m_nMusicSlotState);
    update.m_nCurrentMusicEvent =
        game::Field<std::uint32_t>(
            musicFlow,
            game::layout::MusicFlowCurrentEvent);
    update.m_bMusicStarted =
        accepted &&
        mode == game::layout::MusicFlowModeInteractive;
}

void CInteractiveMusicFlow::StopInteractiveScore(
    SInteractiveMusicFlowUpdate& update)
{
    void* musicFlow = ResolveMusicFlow();
    update.m_pMusicFlow = musicFlow;
    if (!musicFlow)
    {
        return;
    }

    auto& mode = game::Field<int>(
        musicFlow, game::layout::MusicFlowMode);
    update.m_nPreviousMusicMode = mode;
    auto stopInteractive = m_pStopInteractiveOriginal;
    if (!stopInteractive && MatchesNativeCode(
            game::address::function::
                MusicFlowStopInteractive,
            profile::
                kExpectedMusicFlowStopInteractivePrologue))
    {
        stopInteractive = reinterpret_cast<StopInteractiveMusicFn>(
            GameMemory::Rebase(
                game::address::function::MusicFlowStopInteractive));
    }
    if (mode != game::layout::MusicFlowModeInteractive ||
        !stopInteractive)
    {
        update.m_nMusicMode = mode;
        ReleasePursuitAudioGate(&update);
        return;
    }

    stopInteractive(musicFlow);
    update.m_nMusicMode = mode;
    update.m_bMusicStopped =
        mode == game::layout::MusicFlowModeStopped;
    ReleasePursuitAudioGate(&update);
}

int CInteractiveMusicFlow::GetCurrentSlotState(
    void* pMusicFlow) const
{
    if (!IsSupportedMusicFlow(pMusicFlow))
    {
        return -1;
    }

    const int slot = game::Field<int>(
        pMusicFlow,
        game::layout::MusicFlowCurrentSlot);
    if (slot < 0 || slot >= game::music_flow::SlotCount)
    {
        return -1;
    }
    return game::Field<int>(
        pMusicFlow,
        static_cast<std::size_t>(slot) *
                game::layout::MusicFlowSlotStride +
            game::layout::MusicFlowSlotState);
}

bool CInteractiveMusicFlow::IsAudibleSlotState(
    int nState) const
{
    return nState ==
            game::layout::MusicFlowSlotPlaying ||
        nState ==
            game::layout::MusicFlowSlotFading ||
        nState ==
            game::layout::MusicFlowSlotCrossfading;
}

void CInteractiveMusicFlow::RestoreRaceScore(
    SInteractiveMusicFlowUpdate& update)
{
    void* musicFlow = update.m_pMusicFlow;
    if (!musicFlow)
    {
        return;
    }

    if (MatchesNativeCode(
            game::address::function::
                MusicFlowStopInteractive,
            profile::
                kExpectedMusicFlowStopInteractivePrologue))
    {
        const auto stopInteractive =
            reinterpret_cast<StopInteractiveMusicFn>(
                GameMemory::Rebase(
                    game::address::function::
                        MusicFlowStopInteractive));
        stopInteractive(musicFlow);
    }

    const bool hasRaceEvent =
        m_nRaceMusicEvent != 0 &&
        m_nRaceMusicEvent !=
            static_cast<std::uint32_t>(-1);
    if (hasRaceEvent &&
        MatchesNativeCode(
            game::address::function::
                MusicFlowStartLicensed,
            profile::
                kExpectedMusicFlowStartLicensedPrologue))
    {
        const auto startLicensed =
            reinterpret_cast<StartLicensedMusicFn>(
                GameMemory::Rebase(
                    game::address::function::
                        MusicFlowStartLicensed));
        startLicensed(
            musicFlow,
            m_nRaceMusicEvent);
        update.m_bRaceMusicRestored = true;
        update.m_nRestoredRaceEvent =
            m_nRaceMusicEvent;
    }

    m_bRaceFallbackUnavailable = true;
    ReleasePursuitAudioGate(&update);
    update.m_nMusicMode = game::Field<int>(
        musicFlow, game::layout::MusicFlowMode);
    update.m_nMusicSlotState =
        GetCurrentSlotState(musicFlow);
    update.m_bMusicAudible =
        IsAudibleSlotState(
            update.m_nMusicSlotState);
    update.m_bMusicStarted = false;
}

bool CInteractiveMusicFlow::AcquirePursuitAudioGate(
    SInteractiveMusicFlowUpdate& update)
{
    if (m_pPursuitAudioGate)
    {
        if (!GameMemory::IsReadable(
                m_pPursuitAudioGate,
                sizeof(*m_pPursuitAudioGate)))
        {
            m_pPursuitAudioGate = nullptr;
            m_nPursuitAudioGatePrevious = 0;
            return false;
        }

        if (*m_pPursuitAudioGate == 0)
        {
            *m_pPursuitAudioGate = 1;
        }
        update.m_bAudioGateHeld =
            *m_pPursuitAudioGate > 0;
        return update.m_bAudioGateHeld;
    }

    auto** ppAudioManager = reinterpret_cast<void**>(
        GameMemory::Rebase(
            game::address::global::AudioManager));
    if (!GameMemory::IsReadable(
            ppAudioManager, sizeof(*ppAudioManager)) ||
        !GameMemory::IsReadable(
            *ppAudioManager,
            game::layout::AudioManagerMusicContext +
                sizeof(void*)))
    {
        return false;
    }

    void* pMusicContext = game::Field<void*>(
        *ppAudioManager,
        game::layout::AudioManagerMusicContext);
    if (!GameMemory::IsReadable(
            pMusicContext,
            game::layout::
                    AudioManagerPursuitScoreReferences +
                sizeof(int)))
    {
        return false;
    }

    auto* pReferences = reinterpret_cast<int*>(
        static_cast<std::uint8_t*>(pMusicContext) +
        game::layout::
            AudioManagerPursuitScoreReferences);
    if (*pReferences > 0)
    {
        update.m_bAudioGateHeld = true;
        return true;
    }
    if (*pReferences != 0)
    {
        return false;
    }

    m_pPursuitAudioGate = pReferences;
    m_nPursuitAudioGatePrevious = *pReferences;
    *m_pPursuitAudioGate = 1;
    update.m_bAudioGateAcquired = true;
    update.m_bAudioGateHeld = true;
    return true;
}

void CInteractiveMusicFlow::ReleasePursuitAudioGate(
    SInteractiveMusicFlowUpdate* pUpdate)
{
    if (!m_pPursuitAudioGate)
    {
        return;
    }

    if (GameMemory::IsReadable(
            m_pPursuitAudioGate,
            sizeof(*m_pPursuitAudioGate)) &&
        *m_pPursuitAudioGate == 1)
    {
        *m_pPursuitAudioGate =
            m_nPursuitAudioGatePrevious;
        if (pUpdate)
        {
            pUpdate->m_bAudioGateReleased = true;
        }
    }
    m_pPursuitAudioGate = nullptr;
    m_nPursuitAudioGatePrevious = 0;
}

} // namespace cpa::nfs
