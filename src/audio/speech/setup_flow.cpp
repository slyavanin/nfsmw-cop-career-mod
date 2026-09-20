#include "audio/speech/setup_flow.hpp"
#include "platform/game_memory.hpp"
#include "platform/calling_conventions.hpp"
#include "platform/mw05/native.hpp"
#include "platform/mw05/executable_profile.hpp"
namespace cpa::nfs
{
bool SetupFlowView::IsValid() const
{
    return GameMemory::IsReadable(m_object, game::layout::SetupFlowReportingUnit + sizeof(std::int16_t)) &&
           *reinterpret_cast<void***>(m_object) ==
           reinterpret_cast<void**>(GameMemory::Rebase(game::address::vtable::SetupFlow)) &&
           GameMemory::MatchesCode(
           game::address::function::SoundAiSetupFlowUpdate, profile::kExpectedSoundAiSetupFlowUpdatePrologue);
}
int SetupFlowView::GetState() const
{
    return game::Field<int>(m_object, game::layout::SetupFlowState);
}
int SetupFlowView::GetStage() const
{
    return game::Field<int>(m_object, game::layout::SetupFlowStage);
}
void SetupFlowView::SetReportingUnit(
std::int16_t unit) const
{
    game::Field<std::int16_t>(m_object, game::layout::SetupFlowReportingUnit) = unit;
}
void SetupFlowView::SetStage(
int stage) const
{
    game::Field<int>(m_object, game::layout::SetupFlowStage) = stage;
}
bool EAXDispatchView::IsValid() const
{
    return GameMemory::IsReadable(m_object, sizeof(void*)) &&
           *reinterpret_cast<void***>(m_object) ==
           reinterpret_cast<void**>(GameMemory::Rebase(game::address::vtable::EaxDispatch));
}
void EAXDispatchView::AcknowledgePursuit() const
{
    using Call = void(CPA_THISCALL*)(void*);
    GameMemory::RebasedFunction<Call>(game::address::function::EaxDispatchAcknowledgePursuit)(m_object);
}
} // namespace cpa::nfs
