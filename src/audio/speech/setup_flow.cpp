#include "audio/speech/setup_flow.hpp"
#include "platform/sdk.hpp"
#include <NFSMODSDK/Game.MW05/MW05.h>
#include <NFSMODSDK/Game.MW05/Abi/SoundAI.h>
#include <NFSMODSDK/Game.MW05/ExecutableProfile.h>

namespace cpa::nfs
{
bool SetupFlowView::IsValid() const
{
    return GameMemory::IsReadable(m_object, mw05::layout::SetupFlowReportingUnit + sizeof(std::int16_t)) && *
           reinterpret_cast<void***>(m_object) == reinterpret_cast<void**>(
               GameMemory::Rebase(mw05::address::vtable::SetupFlow)) && GameMemory::MatchesCode(
               mw05::address::function::SoundAiSetupFlowUpdate,
               mw05::profile::kExpectedSoundAiSetupFlowUpdatePrologue
           );
}

bool SetupFlowView::CanReset() const
{
    using Profile = mw05::abi::SoundAI;
    if (!GameMemory::IsReadable(m_object, mw05::layout::SetupFlowSize))
    {
        return false;
    }
    auto** table = *reinterpret_cast<void***>(m_object);
    return table == reinterpret_cast<void**>(GameMemory::Rebase(mw05::address::vtable::SetupFlow)) &&
           GameMemory::IsReadable(table, mw05::slot::FlowVirtualCount * sizeof(void*)) && table[mw05::slot::FlowReset]
           == reinterpret_cast<void*>(GameMemory::Rebase(mw05::address::function::SetupFlowReset)) && table[
               mw05::slot::FlowSetState] == reinterpret_cast<void*>(
               GameMemory::Rebase(mw05::address::function::FlowSetState)) && GameMemory::MatchesCode(
               mw05::address::function::SetupFlowReset,
               Profile::SetupFlowResetSignature
           ) && GameMemory::MatchesCode(mw05::address::function::FlowSetState, Profile::FlowSetStateSignature);
}

void SetupFlowView::Reset() const
{
    using Call = void(NFSMOD_THISCALL*)(native::SetupFlow*);
    GameMemory::GetVirtualFunction<Call>(m_object, mw05::slot::FlowReset)(m_object);
}

void SetupFlowView::SetType(int type) const
{
    mw05::GetField<int>(m_object, mw05::layout::SetupFlowType) = type;
}

void SetupFlowView::ClearExchangeFlags() const
{
    mw05::GetField<std::uint8_t>(m_object, mw05::layout::SetupFlowFlag18) = 0;
    mw05::GetField<std::uint8_t>(m_object, mw05::layout::SetupFlowFlag19) = 0;
}

void SetupFlowView::SetState(int state) const
{
    using Call = void(NFSMOD_THISCALL*)(native::SetupFlow*, int);
    GameMemory::GetVirtualFunction<Call>(m_object, mw05::slot::FlowSetState)(m_object, state);
}

int SetupFlowView::GetState() const
{
    return mw05::GetField<int>(m_object, mw05::layout::SetupFlowState);
}

int SetupFlowView::GetStage() const
{
    return mw05::GetField<int>(m_object, mw05::layout::SetupFlowStage);
}

void SetupFlowView::SetReportingUnit(std::int16_t unit) const
{
    mw05::GetField<std::int16_t>(m_object, mw05::layout::SetupFlowReportingUnit) = unit;
}

void SetupFlowView::SetStage(int stage) const
{
    mw05::GetField<int>(m_object, mw05::layout::SetupFlowStage) = stage;
}

bool EAXDispatchView::IsValid() const
{
    return GameMemory::IsReadable(m_object, sizeof(void*)) && *reinterpret_cast<void***>(m_object) == reinterpret_cast<
               void**>(GameMemory::Rebase(mw05::address::vtable::EaxDispatch));
}

void EAXDispatchView::AcknowledgePursuit() const
{
    using Call = void(NFSMOD_THISCALL*)(native::SpeechDispatcher*);
    GameMemory::GetRebasedFunction<Call>(mw05::address::function::EaxDispatchAcknowledgePursuit)(m_object);
}

bool EAXDispatchView::CanReplyRoadblock() const
{
    return IsValid() && GameMemory::MatchesCode(
        mw05::address::function::EaxDispatchRoadblockReply,
        mw05::profile::kExpectedEaxDispatchRoadblockReplyPrologue);
}

void EAXDispatchView::ReplyRoadblock(native::EAXCop* actor, bool pending) const
{
    // 71B06B/71B0E4: reporting cop, pending-placement selector, native subtype.
    // 717740 consumes three arguments (ret 0xC), and reads location from actor.
    using Call = void(NFSMOD_THISCALL*)(native::SpeechDispatcher*, native::EAXCop*, bool, int);
    GameMemory::GetRebasedFunction<Call>(mw05::address::function::EaxDispatchRoadblockReply)(
        m_object, actor, pending, 0);
}
} // namespace cpa::nfs
