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
using StopInteractiveMusicFn =
    void(CPA_THISCALL*)(void*);

constexpr std::uintptr_t kMusicFlowHeapScanBegin =
    0x01000000u;
constexpr std::uintptr_t kMusicFlowHeapScanEnd =
    0x10000000u;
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
    StartInteractiveScore(result);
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

    const auto expectedVtable =
        GameMemory::Rebase(
            game::address::vtable::MusicFlow);
    std::uintptr_t cursor = kMusicFlowHeapScanBegin;
    while (cursor < kMusicFlowHeapScanEnd)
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
            for (;
                 address + sizeof(void*) <= scanEnd;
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
                    return m_pMusicFlow;
                }
            }
        }

        if (regionEnd <= cursor)
        {
            break;
        }
        cursor = regionEnd;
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

    auto& mode = game::Field<int>(
        musicFlow, game::layout::MusicFlowMode);
    update.m_nPreviousMusicMode = mode;
    if (mode == game::layout::MusicFlowModeInteractive)
    {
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

    update.m_bMusicStartAttempted = true;
    const auto tryStartPursuitMusic =
        reinterpret_cast<TryStartPursuitMusicFn>(
            GameMemory::Rebase(
                game::address::function::
                    MusicFlowTryStartPursuitMusic));
    const bool accepted =
        tryStartPursuitMusic(musicFlow);
    update.m_nMusicMode = mode;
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
    if (mode != game::layout::MusicFlowModeInteractive ||
        !MatchesNativeCode(
            game::address::function::
                MusicFlowStopInteractive,
            profile::
                kExpectedMusicFlowStopInteractivePrologue))
    {
        update.m_nMusicMode = mode;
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
}

} // namespace cpa::nfs
