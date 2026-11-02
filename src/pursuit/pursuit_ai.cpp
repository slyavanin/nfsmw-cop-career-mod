#include "pursuit/pursuit_ai.hpp"

#include <NFSMODSDK/Game.MW05/Layouts.h>
#include "vehicle/vehicle.hpp"
#include "game/game.hpp"
#include "platform/sdk.hpp"
#include <NFSMODSDK/Game.MW05/MW05.h>
#include <NFSMODSDK/Game.MW05/Abi/Vehicle.h>
#include <NFSMODSDK/Game.MW05/ExecutableProfile.h>

#include <cstdint>

namespace cpa::nfs
{
IPursuitAIView::NativeType* IPursuitAIView::GetNativeObject() const
{
    return m_object;
}

IVehicleAIView IPursuitAIView::GetVehicleAI() const
{
    return IVehicleAIView(
        m_object
            ? reinterpret_cast<native::IVehicleAI*>(
                reinterpret_cast<std::uint8_t*>(m_object) - mw05::layout::AiCopPursuitInterfaceDelta)
            : nullptr
    );
}

AICommandResult IPursuitAIView::StartPatrol() const
{
    if (!GameMemory::IsReadable(m_object))
    {
        return AICommandResult::InvalidUnit;
    }
    if (!GetVehicleAI().IsPoliceCar() || !GameMemory::MatchesCode(
            mw05::address::function::StartPolicePatrol, mw05::abi::Vehicle::StartPatrolSignature))
    {
        return AICommandResult::Unsupported;
    }
    // This changes local behavior. Removal from the shared pursuit remains
    // the responsibility of the existing assignment/cleanup controller.
    using Function = void(NFSMOD_THISCALL*)(NativeType*);
    GameMemory::GetRebasedFunction<Function>(mw05::address::function::StartPolicePatrol)(m_object);
    return AICommandResult::Submitted;
}

AICommandResult IPursuitAIView::StartPursuit(const CAITarget& target) const
{
    if (!GameMemory::IsReadable(m_object))
    {
        return AICommandResult::InvalidUnit;
    }
    const auto ai = GetVehicleAI();
    if (!ai.IsPoliceCar())
    {
        return AICommandResult::Unsupported;
    }
    if (!g_pGame->pWorld->IsAvailable())
    {
        return AICommandResult::InvalidContext;
    }
    const auto unit = ai.GetVehicle();
    if (!unit.IsValid() || !unit.IsActive() || unit.IsDestroyed())
    {
        return AICommandResult::InvalidUnit;
    }
    if (target.GetKind() != AITargetKind::Object)
    {
        return AICommandResult::InvalidTarget;
    }
    auto* simable = target.GetSimable();
    // Calling the original must preserve the detour's protection of the
    // player when they have a police role, regardless of the vehicle model.
    if (g_pGame->pPlayer->HasPoliceRole() && g_pGame->pPlayer->GetSimable().GetNativeObject() == simable)
    {
        return AICommandResult::InvalidTarget;
    }
    const auto offender = ISimableView(simable).GetVehicle();
    if (!offender.IsValid() || !offender.IsActive() || offender.IsDestroyed() ||
        !offender.IsRacer() || offender.GetNativeObject() == unit.GetNativeObject())
    {
        return AICommandResult::InvalidTarget;
    }
    const auto pursuit = ai.GetPursuit();
    if (!pursuit.IsValid() || pursuit.GetTargetSimable() != simable ||
        pursuit.GetPursuitStatus() == PursuitStatus::Unknown ||
        IsCompletedPursuit(pursuit.GetPursuitStatus(), pursuit.IsPerpBusted()))
    {
        return AICommandResult::InvalidContext;
    }

    bool participant = false;
    // A local pursuit pointer alone does not prove native membership.
    for (int index = 0; index < mw05::layout::PursuitPoliceCapacity; ++index)
    {
        if (pursuit.GetCopVehicle(index) == unit.GetNativeObject())
        {
            participant = true;
            break;
        }
    }
    if (!participant)
    {
        return AICommandResult::InvalidContext;
    }

    // Installation validates the entry before publishing its original. Do not
    // check the overwritten prologue or re-enter the detour when it is active.
    auto function = g_pGame->pPlatform->GetHooks().m_pStartCopPursuit;
    if (!function && GameMemory::MatchesCode(
            mw05::address::function::StartAiCopPursuit, mw05::profile::kExpectedStartCopPursuitPrologue))
    {
        function = GameMemory::GetRebasedFunction<StartPursuitFunction>(mw05::address::function::StartAiCopPursuit);
    }
    if (!function || !GameMemory::IsExecutableAddress(reinterpret_cast<const void*>(function)))
    {
        return AICommandResult::Unsupported;
    }
    function(m_object, target.GetNativeObject(), simable);
    return AICommandResult::Submitted;
}
} // namespace cpa::nfs
