#include "audio/music/music_flow.hpp"
#include "platform/game_memory.hpp"
#include "platform/mw05/native.hpp"
#include "platform/mw05/executable_profile.hpp"

namespace cpa::nfs
{
bool MusicFlowView::IsValid() const
{
    if (!GameMemory::IsReadable(m_object, game::layout::MusicFlowMode + sizeof(std::uint32_t)))
    {
        return false;
    }

    auto** table = *reinterpret_cast<void***>(m_object);
    if (table != reinterpret_cast<void**>(GameMemory::Rebase(game::address::vtable::MusicFlow)) || !
        GameMemory::IsReadable(table + game::slot::MusicFlowLastValidatedSlot, sizeof(void*)))
    {
        return false;
    }

    const int mode = game::GetField<int>(m_object, game::layout::MusicFlowMode);
    const int track = game::GetField<int>(m_object, game::layout::MusicFlowTrack);
    return mode >= game::layout::MusicFlowModeStopped && mode <= game::layout::MusicFlowModeLicensed && track >= 0 &&
           track < game::music_flow::TrackCount && table[game::slot::MusicFlowStartInteractive] == reinterpret_cast<void
               *>(GameMemory::Rebase(game::address::function::MusicFlowStartInteractive));
}

int MusicFlowView::GetMode() const
{
    return IsValid() ? game::GetField<int>(m_object, game::layout::MusicFlowMode) : -1;
}


std::uint32_t MusicFlowView::GetCurrentEvent() const
{
    return game::GetField<std::uint32_t>(m_object, game::layout::MusicFlowCurrentEvent);
}

std::uint32_t MusicFlowView::GetPreviousEvent() const
{
    return game::GetField<std::uint32_t>(m_object, game::layout::MusicFlowPreviousEvent);
}

void MusicFlowView::ClearCurrentEvent() const
{
    game::GetField<std::uint32_t>(m_object, game::layout::MusicFlowCurrentEvent) = 0;
}

std::int8_t MusicFlowView::GetControl() const
{
    return game::GetField<std::int8_t>(m_object, game::layout::MusicFlowControl);
}

std::int8_t MusicFlowView::GetPreviousControl() const
{
    return game::GetField<std::int8_t>(m_object, game::layout::MusicFlowPreviousControl);
}

int MusicFlowView::GetCurrentSlotState() const
{
    if (!IsValid())
    {
        return -1;
    }

    const int slot = game::GetField<int>(m_object, game::layout::MusicFlowCurrentSlot);
    if (slot < 0 || slot >= game::music_flow::SlotCount)
    {
        return -1;
    }
    return game::GetField<int>(
        m_object,
        static_cast<std::size_t>(slot) * game::layout::MusicFlowSlotStride + game::layout::MusicFlowSlotState
    );
}

bool MusicFlowView::TryStartPursuitMusic() const
{
    if (!IsValid() || !GameMemory::MatchesCode(
            game::address::function::MusicFlowTryStartPursuitMusic,
            profile::kExpectedMusicFlowTryStartPursuitPrologue
        ))
    {
        return false;
    }
    using Start = bool(CPA_THISCALL*)(native::MusicFlow*);
    return GameMemory::GetRebasedFunction<Start>(game::address::function::MusicFlowTryStartPursuitMusic)(m_object);
}

bool MusicFlowView::StartInteractive(std::uint32_t event) const
{
    if (!IsValid() || !GameMemory::MatchesCode(
            game::address::function::MusicFlowStartInteractive,
            profile::kExpectedMusicFlowStartInteractivePrologue
        ))
    {
        return false;
    }
    using Start = void(CPA_THISCALL*)(native::MusicFlow*, std::uint32_t);
    GameMemory::GetRebasedFunction<Start>(game::address::function::MusicFlowStartInteractive)(m_object, event);
    return true;
}

bool MusicFlowView::StartLicensed(std::uint32_t event) const
{
    if (!IsValid() || !GameMemory::MatchesCode(
            game::address::function::MusicFlowStartLicensed,
            profile::kExpectedMusicFlowStartLicensedPrologue
        ))
    {
        return false;
    }
    using Start = void(CPA_THISCALL*)(native::MusicFlow*, std::uint32_t);
    GameMemory::GetRebasedFunction<Start>(game::address::function::MusicFlowStartLicensed)(m_object, event);
    return true;
}

bool MusicFlowView::StopInteractive(StopFunction original) const
{
    if (!IsValid())
    {
        return false;
    }
    if (!original)
    {
        if (!GameMemory::MatchesCode(
            game::address::function::MusicFlowStopInteractive,
            profile::kExpectedMusicFlowStopInteractivePrologue
        ))
        {
            return false;
        }
        original = GameMemory::GetRebasedFunction<StopFunction>(game::address::function::MusicFlowStopInteractive);
    }
    original(m_object);
    return true;
}
} // namespace cpa::nfs
