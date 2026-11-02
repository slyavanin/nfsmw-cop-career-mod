#include "pursuit/racer_bust_state.hpp"
#include "vehicle/vehicle.hpp"
#include "platform/sdk.hpp"
#include <NFSMODSDK/Game.MW05/MW05.h>
#include <limits>

namespace cpa::nfs
{
namespace
{
using ReadyFn = bool(NFSMOD_THISCALL*)(void*);
using CommitFn = void(NFSMOD_THISCALL*)(void*);
} // namespace
IRacerBustStateView IRacerBustStateView::Find(const IVehicleView& vehicle)
{
    IRacerBustStateView result;
    result.m_object = vehicle.FindInterface(mw05::address::function::GetRacerBustStateInterfaceHandle);
    return result;
}

bool IRacerBustStateView::IsValid() const
{
    return GameMemory::IsReadable(m_object, mw05::layout::RacerBustStateProgress + sizeof(float)) && *static_cast<void*
               *>(m_object) == reinterpret_cast<void*>(GameMemory::Rebase(
               mw05::address::vtable::RacerBustStateInterface
           ));
}

bool IRacerBustStateView::CanCommit() const
{
    return IsValid() && GameMemory::GetExecutableVirtualFunction<ReadyFn>(m_object, mw05::slot::RacerBustStateReady) &&
           GameMemory::GetExecutableVirtualFunction<CommitFn>(m_object, mw05::slot::RacerBustStateCommit);
}

bool IRacerBustStateView::IsReady() const
{
    const auto ready = IsValid()
                           ? GameMemory::GetExecutableVirtualFunction<ReadyFn>(m_object, mw05::slot::RacerBustStateReady)
                           : nullptr;
    return ready && ready(m_object);
}

bool IRacerBustStateView::Commit() const
{
    const auto commit = IsValid()
                            ? GameMemory::GetExecutableVirtualFunction<CommitFn>(
                                m_object,
                                mw05::slot::RacerBustStateCommit
                            )
                            : nullptr;
    if (!commit)
    {
        return false;
    }
    commit(m_object);
    return true;
}

float IRacerBustStateView::GetProgress() const
{
    return IsValid()
               ? mw05::GetField<float>(m_object, mw05::layout::RacerBustStateProgress)
               : std::numeric_limits<float>::quiet_NaN();
}

bool IRacerBustStateView::SetProgress(float progress) const
{
    if (!IsValid())
    {
        return false;
    }
    mw05::GetField<float>(m_object, mw05::layout::RacerBustStateProgress) = progress;
    return true;
}
} // namespace cpa::nfs
