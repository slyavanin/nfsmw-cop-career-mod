#include "audio/speech/roadblock_flow.hpp"
#include "platform/game_memory.hpp"
#include "platform/calling_conventions.hpp"
#include "platform/mw05/native.hpp"
#include "platform/mw05/executable_profile.hpp"

namespace cpa::nfs
{
bool RoadblockFlowView::IsReadable() const
{
    return GameMemory::IsReadable(m_object, game::layout::RoadblockFlowFlags + sizeof(std::uint32_t));
}

bool RoadblockFlowView::CanUpdate() const
{
    if (!IsReadable())
    {
        return false;
    }
    auto** table = *reinterpret_cast<void***>(m_object);
    return table == reinterpret_cast<void**>(GameMemory::Rebase(game::address::vtable::RoadblockFlow)) &&
           GameMemory::IsReadable(table + game::slot::RoadblockFlowUpdate, sizeof(void*)) && table[
               game::slot::RoadblockFlowUpdate] == reinterpret_cast<void*>(GameMemory::Rebase(
               game::address::function::SoundAiRoadblockFlowUpdate
           )) && GameMemory::MatchesCode(
               game::address::function::SoundAiRoadblockFlowUpdate,
               profile::kExpectedSoundAiRoadblockFlowUpdatePrologue
           );
}

std::uint32_t RoadblockFlowView::GetFlags() const
{
    return game::GetField<std::uint32_t>(m_object, game::layout::RoadblockFlowFlags);
}

void RoadblockFlowView::Update() const
{
    using Call = void(CPA_THISCALL*)(native::RoadblockFlow*);
    GameMemory::GetVirtualFunction<Call>(m_object, game::slot::RoadblockFlowUpdate)(m_object);
}

void RoadblockFlowView::MarkRequestReported() const
{
    game::GetField<std::uint32_t>(m_object, game::layout::RoadblockFlowFlags) |=
        game::layout::RoadblockFlowRequestReported;
}

bool StrategyFlowView::ReadStage(int& stage) const
{
    if (!GameMemory::IsReadable(m_object, game::layout::StrategyFlowStage + sizeof(int)))
    {
        return false;
    }
    stage = game::GetField<int>(m_object, game::layout::StrategyFlowStage);
    return true;
}
} // namespace cpa::nfs
