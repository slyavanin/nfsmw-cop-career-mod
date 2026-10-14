#include "audio/speech/setup_flow.hpp"
#include "platform/game_memory.hpp"
#include "platform/calling_conventions.hpp"
#include "platform/mw05/native.hpp"
#include "platform/mw05/sound_ai.hpp"
#include "platform/mw05/executable_profile.hpp"

namespace cpa::nfs
{
bool SetupFlowView::IsValid() const
{
    return GameMemory::IsReadable(m_object, game::layout::SetupFlowReportingUnit + sizeof(std::int16_t)) && *
           reinterpret_cast<void***>(m_object) == reinterpret_cast<void**>(
               GameMemory::Rebase(game::address::vtable::SetupFlow)) && GameMemory::MatchesCode(
               game::address::function::SoundAiSetupFlowUpdate,
               profile::kExpectedSoundAiSetupFlowUpdatePrologue
           );
}

bool SetupFlowView::CanReset() const
{
    using Profile = game::mw05::SoundAI;
    if (!GameMemory::IsReadable(m_object, game::layout::SetupFlowSize))
    {
        return false;
    }
    auto** table = *reinterpret_cast<void***>(m_object);
    return table == reinterpret_cast<void**>(GameMemory::Rebase(game::address::vtable::SetupFlow)) &&
           GameMemory::IsReadable(table, game::slot::FlowVirtualCount * sizeof(void*)) && table[game::slot::FlowReset]
           == reinterpret_cast<void*>(GameMemory::Rebase(game::address::function::SetupFlowReset)) && table[
               game::slot::FlowSetState] == reinterpret_cast<void*>(
               GameMemory::Rebase(game::address::function::FlowSetState)) && GameMemory::MatchesCode(
               game::address::function::SetupFlowReset,
               Profile::SetupFlowResetSignature
           ) && GameMemory::MatchesCode(game::address::function::FlowSetState, Profile::FlowSetStateSignature);
}

void SetupFlowView::Reset() const
{
    using Call = void(CPA_THISCALL*)(native::SetupFlow*);
    GameMemory::GetVirtualFunction<Call>(m_object, game::slot::FlowReset)(m_object);
}

void SetupFlowView::SetType(int type) const
{
    game::GetField<int>(m_object, game::layout::SetupFlowType) = type;
}

void SetupFlowView::ClearExchangeFlags() const
{
    game::GetField<std::uint8_t>(m_object, game::layout::SetupFlowFlag18) = 0;
    game::GetField<std::uint8_t>(m_object, game::layout::SetupFlowFlag19) = 0;
}

void SetupFlowView::SetState(int state) const
{
    using Call = void(CPA_THISCALL*)(native::SetupFlow*, int);
    GameMemory::GetVirtualFunction<Call>(m_object, game::slot::FlowSetState)(m_object, state);
}

int SetupFlowView::GetState() const
{
    return game::GetField<int>(m_object, game::layout::SetupFlowState);
}

int SetupFlowView::GetStage() const
{
    return game::GetField<int>(m_object, game::layout::SetupFlowStage);
}

void SetupFlowView::SetReportingUnit(std::int16_t unit) const
{
    game::GetField<std::int16_t>(m_object, game::layout::SetupFlowReportingUnit) = unit;
}

void SetupFlowView::SetStage(int stage) const
{
    game::GetField<int>(m_object, game::layout::SetupFlowStage) = stage;
}

bool EAXDispatchView::IsValid() const
{
    return GameMemory::IsReadable(m_object, sizeof(void*)) && *reinterpret_cast<void***>(m_object) == reinterpret_cast<
               void**>(GameMemory::Rebase(game::address::vtable::EaxDispatch));
}

void EAXDispatchView::AcknowledgePursuit() const
{
    using Call = void(CPA_THISCALL*)(native::SpeechDispatcher*);
    GameMemory::GetRebasedFunction<Call>(game::address::function::EaxDispatchAcknowledgePursuit)(m_object);
}

bool EAXDispatchView::CanReplyRoadblock() const
{
    return IsValid() && GameMemory::MatchesCode(
        game::address::function::EaxDispatchRoadblockReply,
        profile::kExpectedEaxDispatchRoadblockReplyPrologue);
}

void EAXDispatchView::ReplyRoadblock(native::EAXCop* actor, bool pending) const
{
    // 71B06B/71B0E4: reporting cop, pending-placement selector, native subtype.
    // 717740 consumes three arguments (ret 0xC), and reads location from actor.
    using Call = void(CPA_THISCALL*)(native::SpeechDispatcher*, native::EAXCop*, bool, int);
    GameMemory::GetRebasedFunction<Call>(game::address::function::EaxDispatchRoadblockReply)(
        m_object, actor, pending, 0);
}
} // namespace cpa::nfs
