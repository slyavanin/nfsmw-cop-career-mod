#include "audio/speech/roadblock_flow.hpp"
#include "platform/sdk.hpp"
#include <NFSMODSDK/Game.MW05/MW05.h>
#include <NFSMODSDK/Game.MW05/ExecutableProfile.h>

namespace cpa::nfs
{
bool RoadblockFlowView::IsReadable() const
{
    return GameMemory::IsReadable(m_object, mw05::layout::RoadblockFlowFlags + sizeof(std::uint32_t));
}

bool RoadblockFlowView::CanUpdate() const
{
    if (!IsReadable())
    {
        return false;
    }
    auto** table = *reinterpret_cast<void***>(m_object);
    return table == reinterpret_cast<void**>(GameMemory::Rebase(mw05::address::vtable::RoadblockFlow)) &&
           GameMemory::IsReadable(table + mw05::slot::RoadblockFlowUpdate, sizeof(void*)) && table[
               mw05::slot::RoadblockFlowUpdate] == reinterpret_cast<void*>(GameMemory::Rebase(
               mw05::address::function::SoundAiRoadblockFlowUpdate
           )) && GameMemory::MatchesCode(
               mw05::address::function::SoundAiRoadblockFlowUpdate,
               mw05::profile::kExpectedSoundAiRoadblockFlowUpdatePrologue
           );
}

std::uint32_t RoadblockFlowView::GetFlags() const
{
    return mw05::GetField<std::uint32_t>(m_object, mw05::layout::RoadblockFlowFlags);
}

void RoadblockFlowView::Update() const
{
    using Call = void(NFSMOD_THISCALL*)(native::RoadblockFlow*);
    GameMemory::GetVirtualFunction<Call>(m_object, mw05::slot::RoadblockFlowUpdate)(m_object);
}

void RoadblockFlowView::MarkRequestReported() const
{
    mw05::GetField<std::uint32_t>(m_object, mw05::layout::RoadblockFlowFlags) |=
        mw05::layout::RoadblockFlowRequestReported;
}

bool StrategyFlowView::ReadStage(int& stage) const
{
    if (!GameMemory::IsReadable(m_object, mw05::layout::StrategyFlowStage + sizeof(int)))
    {
        return false;
    }
    stage = mw05::GetField<int>(m_object, mw05::layout::StrategyFlowStage);
    return true;
}
} // namespace cpa::nfs
