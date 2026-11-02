#include "audio/music/music_flow.hpp"
#include "platform/sdk.hpp"
#include <NFSMODSDK/Game.MW05/MW05.h>
#include <NFSMODSDK/Game.MW05/ExecutableProfile.h>

namespace cpa::nfs
{
bool MusicFlowView::IsValid() const
{
    if (!GameMemory::IsReadable(m_object, mw05::layout::MusicFlowMode + sizeof(std::uint32_t)))
    {
        return false;
    }

    auto** table = *reinterpret_cast<void***>(m_object);
    if (table != reinterpret_cast<void**>(GameMemory::Rebase(mw05::address::vtable::MusicFlow)) || !
        GameMemory::IsReadable(table + mw05::slot::MusicFlowLastValidatedSlot, sizeof(void*)))
    {
        return false;
    }

    const int mode = mw05::GetField<int>(m_object, mw05::layout::MusicFlowMode);
    const int track = mw05::GetField<int>(m_object, mw05::layout::MusicFlowTrack);
    return mode >= mw05::layout::MusicFlowModeStopped && mode <= mw05::layout::MusicFlowModeLicensed && track >= 0 &&
           track < mw05::music_flow::TrackCount && table[mw05::slot::MusicFlowStartInteractive] == reinterpret_cast<void
               *>(GameMemory::Rebase(mw05::address::function::MusicFlowStartInteractive));
}

int MusicFlowView::GetMode() const
{
    return IsValid() ? mw05::GetField<int>(m_object, mw05::layout::MusicFlowMode) : -1;
}


std::uint32_t MusicFlowView::GetCurrentEvent() const
{
    return mw05::GetField<std::uint32_t>(m_object, mw05::layout::MusicFlowCurrentEvent);
}

std::uint32_t MusicFlowView::GetPreviousEvent() const
{
    return mw05::GetField<std::uint32_t>(m_object, mw05::layout::MusicFlowPreviousEvent);
}

void MusicFlowView::ClearCurrentEvent() const
{
    mw05::GetField<std::uint32_t>(m_object, mw05::layout::MusicFlowCurrentEvent) = 0;
}

std::int8_t MusicFlowView::GetControl() const
{
    return mw05::GetField<std::int8_t>(m_object, mw05::layout::MusicFlowControl);
}

std::int8_t MusicFlowView::GetPreviousControl() const
{
    return mw05::GetField<std::int8_t>(m_object, mw05::layout::MusicFlowPreviousControl);
}

int MusicFlowView::GetCurrentSlotState() const
{
    if (!IsValid())
    {
        return -1;
    }

    const int slot = mw05::GetField<int>(m_object, mw05::layout::MusicFlowCurrentSlot);
    if (slot < 0 || slot >= mw05::music_flow::SlotCount)
    {
        return -1;
    }
    return mw05::GetField<int>(
        m_object,
        static_cast<std::size_t>(slot) * mw05::layout::MusicFlowSlotStride + mw05::layout::MusicFlowSlotState
    );
}

bool MusicFlowView::TryStartPursuitMusic() const
{
    if (!IsValid() || !GameMemory::MatchesCode(
            mw05::address::function::MusicFlowTryStartPursuitMusic,
            mw05::profile::kExpectedMusicFlowTryStartPursuitPrologue
        ))
    {
        return false;
    }
    using Start = bool(NFSMOD_THISCALL*)(native::MusicFlow*);
    return GameMemory::GetRebasedFunction<Start>(mw05::address::function::MusicFlowTryStartPursuitMusic)(m_object);
}

bool MusicFlowView::StartInteractive(std::uint32_t event) const
{
    if (!IsValid() || !GameMemory::MatchesCode(
            mw05::address::function::MusicFlowStartInteractive,
            mw05::profile::kExpectedMusicFlowStartInteractivePrologue
        ))
    {
        return false;
    }
    using Start = void(NFSMOD_THISCALL*)(native::MusicFlow*, std::uint32_t);
    GameMemory::GetRebasedFunction<Start>(mw05::address::function::MusicFlowStartInteractive)(m_object, event);
    return true;
}

bool MusicFlowView::StartLicensed(std::uint32_t event) const
{
    if (!IsValid() || !GameMemory::MatchesCode(
            mw05::address::function::MusicFlowStartLicensed,
            mw05::profile::kExpectedMusicFlowStartLicensedPrologue
        ))
    {
        return false;
    }
    using Start = void(NFSMOD_THISCALL*)(native::MusicFlow*, std::uint32_t);
    GameMemory::GetRebasedFunction<Start>(mw05::address::function::MusicFlowStartLicensed)(m_object, event);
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
            mw05::address::function::MusicFlowStopInteractive,
            mw05::profile::kExpectedMusicFlowStopInteractivePrologue
        ))
        {
            return false;
        }
        original = GameMemory::GetRebasedFunction<StopFunction>(mw05::address::function::MusicFlowStopInteractive);
    }
    original(m_object);
    return true;
}
} // namespace cpa::nfs
