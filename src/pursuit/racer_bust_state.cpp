#include "pursuit/racer_bust_state.hpp"
#include "vehicle/vehicle.hpp"
#include "platform/calling_conventions.hpp"
#include "platform/game_memory.hpp"
#include "platform/mw05/native.hpp"
#include <limits>

namespace cpa::nfs
{
namespace
{
using ReadyFn = bool(CPA_THISCALL*)(void*);
using CommitFn = void(CPA_THISCALL*)(void*);
} // namespace
IRacerBustStateView IRacerBustStateView::Find(const IVehicleView& vehicle)
{
    IRacerBustStateView result;
    result.m_object = vehicle.FindInterface(game::address::function::GetRacerBustStateInterfaceHandle);
    return result;
}

bool IRacerBustStateView::IsValid() const
{
    return GameMemory::IsReadable(m_object, game::layout::RacerBustStateProgress + sizeof(float)) && *static_cast<void*
               *>(m_object) == reinterpret_cast<void*>(GameMemory::Rebase(
               game::address::vtable::RacerBustStateInterface
           ));
}

bool IRacerBustStateView::CanCommit() const
{
    return IsValid() && GameMemory::GetExecutableVirtualFunction<ReadyFn>(m_object, game::slot::RacerBustStateReady) &&
           GameMemory::GetExecutableVirtualFunction<CommitFn>(m_object, game::slot::RacerBustStateCommit);
}

bool IRacerBustStateView::IsReady() const
{
    const auto ready = IsValid()
                           ? GameMemory::GetExecutableVirtualFunction<ReadyFn>(m_object, game::slot::RacerBustStateReady)
                           : nullptr;
    return ready && ready(m_object);
}

bool IRacerBustStateView::Commit() const
{
    const auto commit = IsValid()
                            ? GameMemory::GetExecutableVirtualFunction<CommitFn>(
                                m_object,
                                game::slot::RacerBustStateCommit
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
               ? game::GetField<float>(m_object, game::layout::RacerBustStateProgress)
               : std::numeric_limits<float>::quiet_NaN();
}

bool IRacerBustStateView::SetProgress(float progress) const
{
    if (!IsValid())
    {
        return false;
    }
    game::GetField<float>(m_object, game::layout::RacerBustStateProgress) = progress;
    return true;
}
} // namespace cpa::nfs
