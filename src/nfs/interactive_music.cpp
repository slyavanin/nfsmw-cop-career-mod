#include "nfs/interactive_music.hpp"

#include <windows.h>

#include <algorithm>
#include <cstdint>
#include <cstring>

#include "core/calling_conventions.hpp"
#include "core/game_memory.hpp"
#include "nfs/executable_profile.hpp"
#include "nfs/game_memory.hpp"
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
using SetInteractiveControlFn =
    void(CPA_THISCALL*)(void*, const void*);

constexpr std::uintptr_t kMusicFlowHeapScanBegin =
    0x01000000u;
constexpr std::uintptr_t kMusicFlowHeapScanEnd =
    0x10000000u;
constexpr std::size_t kMusicFlowDiscoveryBudget =
    1024u * 1024u;
constexpr DWORD kMusicFlowDiscoverySweepIntervalMs = 1000u;
constexpr std::uint32_t kDefaultPursuitMusicEvent =
    0x016E7282u;
constexpr DWORD kRaceInteractiveStartupTimeoutMs = 8000;
bool IsReadableRegion(const MEMORY_BASIC_INFORMATION& region)
{
    if (region.State != MEM_COMMIT ||
        (region.Protect & PAGE_GUARD) != 0 ||
        (region.Protect & PAGE_NOACCESS) != 0)
    {
        return false;
    }

    const DWORD protection = region.Protect & 0xFFu;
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

SInteractiveMusicFlowUpdate CInteractiveMusicFlow::Synchronize(
    void* pSoundAiActivity,
    const SPolicePursuitMusicUpdate& update)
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
    if (!pSoundAi ||
        !CAIPursuit(update.m_pPursuit).IsValid())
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
        m_pPublishedPursuit != update.m_pPursuit;
    auto& nState = game::Field<int>(
        pSoundAi, game::layout::SoundAiPursuitState);
    auto& nFocus = game::Field<int>(
        pSoundAi, game::layout::SoundAiFocus);
    auto& nFlags = game::Field<std::uint32_t>(
        pSoundAi, game::layout::SoundAiFlags);
    result.m_nPreviousState = nState;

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

    m_pPublishedSoundAi = pSoundAi;
    m_pPublishedPursuit = update.m_pPursuit;
    result.m_nState = nState;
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
    StopInteractiveScore(result);
    Reset();
    return result;
}

void CInteractiveMusicFlow::Reset()
{
    m_pPublishedSoundAi = nullptr;
    m_pPublishedPursuit = nullptr;
    ResetRaceFallback();
    ReleaseRaceAudioGate();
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
    const SPolicePursuitMusicUpdate& source,
    SInteractiveMusicFlowUpdate& update)
{
    if (!source.m_bControlValid ||
        !update.m_pMusicFlow ||
        update.m_nMusicMode !=
            game::layout::MusicFlowModeInteractive ||
        IsAudioPaused() ||
        !MatchesNativeCode(
            game::address::function::MusicFlowSetControl,
            profile::kExpectedMusicFlowSetControlPrologue))
    {
        return;
    }

    // The native Control subscriber reads the signed dword at +0x18 from
    // MNotifyMusicFlow. Supplying that exact message shape preserves the
    // game's own interactive bank, state transitions and stem mixer.
    std::uint8_t message[0x1Cu]{};
    const int control =
        std::clamp(source.m_nControl, 0, 127);
    std::memcpy(
        message + 0x18u,
        &control,
        sizeof(control));
    reinterpret_cast<SetInteractiveControlFn>(
        GameMemory::Rebase(
            game::address::function::MusicFlowSetControl))(
                update.m_pMusicFlow,
                message);
    update.m_bControlPublished = true;
    update.m_nControl = control;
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
            table + 16, sizeof(void*)))
    {
        return false;
    }

    const int mode = game::Field<int>(
        pMusicFlow, game::layout::MusicFlowMode);
    const int track = game::Field<int>(
        pMusicFlow, game::layout::MusicFlowTrack);
    return mode >= game::layout::MusicFlowModeStopped &&
        mode <= game::layout::MusicFlowModeLicensed &&
        track >= 0 && track < 4 &&
        table[15] == reinterpret_cast<void*>(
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
    if (update.m_bRaceOperation &&
        !AcquireRaceAudioGate(update))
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
        ReleaseRaceAudioGate(&update);
        update.m_nMusicMode = mode;
        update.m_nRestoredRaceEvent =
            m_nRaceMusicEvent;
        return;
    }

    if (mode == game::layout::MusicFlowModeInteractive)
    {
        if (update.m_bRaceOperation &&
            update.m_bMusicAudible)
        {
            // A pursuit bank which has produced one audible slot is valid.
            // Interactive music legitimately exposes a non-playing slot for
            // a frame while changing stems; that transition must not be
            // mistaken for a failed race-bank load after the startup timer.
            m_bRaceInteractiveConfirmed = true;
        }
        if (update.m_bRaceOperation &&
            !m_bRaceInteractiveConfirmed &&
            m_pRaceFallbackPursuit ==
                update.m_pPursuit &&
            !update.m_bMusicAudible &&
            m_dwRaceFallbackStartedAt != 0 &&
            static_cast<std::int32_t>(
                GetTickCount() -
                (m_dwRaceFallbackStartedAt +
                 kRaceInteractiveStartupTimeoutMs)) >= 0)
        {
            RestoreRaceScore(update);
            return;
        }
        update.m_nMusicMode = mode;
        update.m_bMusicStarted =
            update.m_bMusicAudible;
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
    update.m_nMusicMode = mode;
    update.m_nMusicSlotState =
        GetCurrentSlotState(musicFlow);
    update.m_bMusicAudible =
        IsAudibleSlotState(
            update.m_nMusicSlotState);
    update.m_bMusicStarted =
        accepted &&
        mode == game::layout::MusicFlowModeInteractive &&
        update.m_bMusicAudible;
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
    if (mode != game::layout::MusicFlowModeInteractive ||
        !MatchesNativeCode(
            game::address::function::
                MusicFlowStopInteractive,
            profile::
                kExpectedMusicFlowStopInteractivePrologue))
    {
        update.m_nMusicMode = mode;
        ReleaseRaceAudioGate(&update);
        return;
    }

    const auto stopInteractive =
        reinterpret_cast<StopInteractiveMusicFn>(
            GameMemory::Rebase(
                game::address::function::
                    MusicFlowStopInteractive));
    stopInteractive(musicFlow);
    update.m_nMusicMode = mode;
    update.m_bMusicStopped =
        mode == game::layout::MusicFlowModeStopped;
    ReleaseRaceAudioGate(&update);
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
    if (slot < 0 || slot >= 4)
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
    ReleaseRaceAudioGate(&update);
    update.m_nMusicMode = game::Field<int>(
        musicFlow, game::layout::MusicFlowMode);
    update.m_nMusicSlotState =
        GetCurrentSlotState(musicFlow);
    update.m_bMusicAudible =
        IsAudibleSlotState(
            update.m_nMusicSlotState);
    update.m_bMusicStarted = false;
}

bool CInteractiveMusicFlow::AcquireRaceAudioGate(
    SInteractiveMusicFlowUpdate& update)
{
    if (m_pRaceAudioGate)
    {
        if (!GameMemory::IsReadable(
                m_pRaceAudioGate,
                sizeof(*m_pRaceAudioGate)))
        {
            m_pRaceAudioGate = nullptr;
            m_nRaceAudioGatePrevious = 0;
            return false;
        }

        if (*m_pRaceAudioGate == 0)
        {
            *m_pRaceAudioGate = 1;
        }
        update.m_bRaceAudioGateHeld =
            *m_pRaceAudioGate > 0;
        return update.m_bRaceAudioGateHeld;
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
        update.m_bRaceAudioGateHeld = true;
        return true;
    }
    if (*pReferences != 0)
    {
        return false;
    }

    m_pRaceAudioGate = pReferences;
    m_nRaceAudioGatePrevious = *pReferences;
    *m_pRaceAudioGate = 1;
    update.m_bRaceAudioGateAcquired = true;
    update.m_bRaceAudioGateHeld = true;
    return true;
}

void CInteractiveMusicFlow::ReleaseRaceAudioGate(
    SInteractiveMusicFlowUpdate* pUpdate)
{
    if (!m_pRaceAudioGate)
    {
        return;
    }

    if (GameMemory::IsReadable(
            m_pRaceAudioGate,
            sizeof(*m_pRaceAudioGate)) &&
        *m_pRaceAudioGate == 1)
    {
        *m_pRaceAudioGate =
            m_nRaceAudioGatePrevious;
        if (pUpdate)
        {
            pUpdate->m_bRaceAudioGateReleased = true;
        }
    }
    m_pRaceAudioGate = nullptr;
    m_nRaceAudioGatePrevious = 0;
}

} // namespace cpa::nfs
